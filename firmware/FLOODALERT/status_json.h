// status_json.h - pure status payload serializer for FLOODALERT.
//
// No Arduino dependencies: included by FLOODALERT.ino (and through it by
// mqtt.h) and by tests/native, so the board and the host run the same code.
//
// The caller fills a plain FaStatusSnapshot (values and codes only) and
// gets the complete payload text back. Key order, spellings, derived
// values (led, status label, wifi mode/state keys, mode/boot keys,
// timestamp text) and the MQTT alias tail are decided inside this module;
// callers cannot produce an inconsistent payload. Returns false when the
// inputs are invalid or the buffer would truncate; on false the buffer
// contents are unspecified and must not be sent or published.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "logic.h"   // faModeKeyFor, faNetStateKey, FA_MODE_* / FA_NET_* codes
#if defined(FLOODALERT_MODE_4LEVEL)
#include "logic4.h"  // faWaterLevelLabel (hanya segmen 4-level)
#endif

// Snapshot boot-phase codes. The sketch mirrors these values in its own
// BootPhase enum; captureStatus() static_asserts that they stay aligned.
enum FaStatusBootPhase {
  FA_STATUS_BOOT_WIFI = 0,
  FA_STATUS_BOOT_I2C = 1,
  FA_STATUS_BOOT_READY = 2,
};

// Plain status values. String pointers are borrowed for the call only and
// may be null (rendered as ""); ssid/ip are owned arrays so a snapshot
// captured by value stays valid. Derived keys are never fields: led comes
// from led_red, the status label from water_level, wifi.mode and
// wifi_state from net_state, mode/boot keys from their codes, and the
// timestamp text from uptime_s.
struct FaStatusSnapshot {
  int sensor_raw;
  float sensor_v;
  bool wet;
  bool alarm;
  bool sensor_fault;
  bool led_red;
  bool led_green;
  bool buzzer;
  int sensor_on;
  int sensor_off;
  bool lcd_ok;
  unsigned int lcd_addr;
  unsigned long uptime_s;
  int mode;
  int delay_s;
  int boot_phase;
  int i2c_devices;
  int net_state;
  bool ota_enabled;
  bool mqtt_enabled;
  int hist_len;

  const char *device_id;
  int water_level;
  bool level_active[4];
  char wifi_ssid[64];
  int wifi_rssi;
  const char *firmware;
  char ip[64];
};

static inline const char *faStatusOnOff(bool value) {
  return value ? "true" : "false";
}

static inline const char *faStatusBootKey(int boot_phase) {
  switch (boot_phase) {
    case FA_STATUS_BOOT_READY:
      return "ready";
    case FA_STATUS_BOOT_I2C:
      return "i2c";
    default:
      return "wifi";
  }
}

// Nested wifi.mode spelling, deliberately distinct from wifi_state:
// its fallback is "unknown", never "connecting".
static inline const char *faStatusWifiModeKey(int net_state) {
  switch (net_state) {
    case FA_NET_STA:
      return "sta";
    case FA_NET_AP:
      return "ap";
    default:
      return "unknown";
  }
}

static inline const char *faStatusTextOrEmpty(const char *text) {
  return text ? text : "";
}

// Escape one borrowed string into out[0..outSize), including the final NUL.
// False means the escaped value would not fit: the caller aborts rendering
// rather than emitting a partial (malformed) string. Null is rendered as "".
// Ordinary bytes are copied unchanged, so existing payloads stay identical.
static inline bool faStatusJsonEscape(const char *src, char *out, size_t outSize) {
  if (!out || outSize == 0) return false;
  if (!src) src = "";
  size_t used = 0;
  for (const unsigned char *p = (const unsigned char *)src; *p != '\0'; ++p) {
    const unsigned char c = *p;
    char add[6];
    size_t addLen = 1;
    add[0] = (char)c;
    if (c == '"' || c == '\\') {
      add[0] = '\\';
      add[1] = (char)c;
      addLen = 2;
    } else if (c < 0x20) {
      const char *hex = "0123456789ABCDEF";
      add[0] = '\\';
      add[1] = 'u';
      add[2] = '0';
      add[3] = '0';
      add[4] = hex[(c >> 4) & 0x0Fu];
      add[5] = hex[c & 0x0Fu];
      addLen = 6;
    }
    // Need room for the escaped bytes plus the terminating NUL. used is
    // always <= outSize - 1, so the subtraction cannot wrap.
    if (addLen >= outSize - used) return false;
    for (size_t i = 0; i < addLen; ++i) out[used + i] = add[i];
    used += addLen;
  }
  out[used] = '\0';
  return true;
}

// Serialize *in into buf[0..size). True only when the complete payload
// text plus NUL fits. The four-level segment renders only under
// FLOODALERT_MODE_4LEVEL; the led_red/led_green aliases render only when
// mqttExtras is set. Network-identifying fields (device_id, wifi.ssid,
// wifi.rssi, ip) render only when showNetwork is true: an unauthenticated
// reader of a publicly readable /api/status must not learn them.
static inline bool faStatusJsonRenderScoped(const FaStatusSnapshot *in,
                                            char *buf, size_t size,
                                            bool mqttExtras,
                                            bool showNetwork) {
  if (!in || !buf || size == 0) return false;

  // Alias tail is composed first so the main snprintf receives exactly one
  // %s argument for it (avoids -Wformat-extra-args).
  char aliasTail[48];
  if (mqttExtras) {
    snprintf(aliasTail, sizeof(aliasTail),
             ",\"led_red\":%s,\"led_green\":%s", faStatusOnOff(in->led_red),
             faStatusOnOff(in->led_green));
  } else {
    aliasTail[0] = '\0';
  }

#if defined(FLOODALERT_MODE_4LEVEL)
  // Bounded local buffers; the two arrays can need up to six bytes per input
  // byte. Any value that does not fit fails the whole render (no truncation).
  char firmwareEsc[256];
  if (!faStatusJsonEscape(faStatusTextOrEmpty(in->firmware), firmwareEsc,
                          sizeof(firmwareEsc))) {
    return false;
  }
  // Segmen jaringan dipisah supaya identitas perangkat (device_id, ssid,
  // rssi, ip) bisa dihilangkan untuk pembaca publik tanpa menduplikasi
  // seluruh format. Mode wifi tetap tampil: itu keadaan jaringan, bukan
  // identitas perangkat.
  char deviceIdSeg[320] = "";
  char wifiSeg[512];
  char ipSeg[512] = "";
  int segN;
  if (showNetwork) {
    char deviceIdEsc[256];
    char ssidEsc[sizeof(in->wifi_ssid) * 6];
    char ipEsc[sizeof(in->ip) * 6];
    if (!faStatusJsonEscape(faStatusTextOrEmpty(in->device_id), deviceIdEsc,
                            sizeof(deviceIdEsc)) ||
        !faStatusJsonEscape(in->wifi_ssid, ssidEsc, sizeof(ssidEsc)) ||
        !faStatusJsonEscape(in->ip, ipEsc, sizeof(ipEsc))) {
      return false;
    }
    segN = snprintf(deviceIdSeg, sizeof(deviceIdSeg), ",\"device_id\":\"%s\"",
                    deviceIdEsc);
    if (segN < 0 || (size_t)segN >= sizeof(deviceIdSeg)) return false;
    segN = snprintf(wifiSeg, sizeof(wifiSeg),
                    ",\"wifi\":{\"mode\":\"%s\",\"ssid\":\"%s\",\"rssi\":%d}",
                    faStatusWifiModeKey(in->net_state), ssidEsc, in->wifi_rssi);
    if (segN < 0 || (size_t)segN >= sizeof(wifiSeg)) return false;
    segN = snprintf(ipSeg, sizeof(ipSeg), ",\"ip\":\"%s\"", ipEsc);
    if (segN < 0 || (size_t)segN >= sizeof(ipSeg)) return false;
  } else {
    segN = snprintf(wifiSeg, sizeof(wifiSeg), ",\"wifi\":{\"mode\":\"%s\"}",
                    faStatusWifiModeKey(in->net_state));
    if (segN < 0 || (size_t)segN >= sizeof(wifiSeg)) return false;
  }
  char tsText[24];
  snprintf(tsText, sizeof(tsText), "%lu", (unsigned long)in->uptime_s);
#endif

  const int n =
      snprintf(buf, size,
               "{\"sensor_raw\":%d,\"sensor_v\":%.3f,\"wet\":%s,\"alarm\":%s,"
               "\"sensor_fault\":%s,\"led\":%s,\"buzzer\":%s,"
               "\"sensor_on\":%d,\"sensor_off\":%d,"
               "\"lcd\":%s,\"lcd_addr\":\"0x%02X\",\"uptime_s\":%lu,"
               "\"mode\":\"%s\",\"delay_s\":%d,"
               "\"boot_phase\":\"%s\",\"i2c_devices\":%d,\"wifi_state\":\"%s\","
               "\"ota_enabled\":%s,\"mqtt_enabled\":%s,"
               "\"hist_len\":%d"
#if defined(FLOODALERT_MODE_4LEVEL)
               "%s,\"online\":true,\"water_level\":%d,"
               "\"sensors\":{\"level_1\":%s,\"level_2\":%s,\"level_3\":%s,"
               "\"level_4\":%s},"
               "\"status\":\"%s\",\"timestamp\":\"%s\""
               "%s"
               ",\"firmware\":\"%s\""
               "%s"
#endif
               "%s}",
               in->sensor_raw, (double)in->sensor_v, faStatusOnOff(in->wet),
               faStatusOnOff(in->alarm), faStatusOnOff(in->sensor_fault),
               faStatusOnOff(in->led_red), faStatusOnOff(in->buzzer),
               in->sensor_on, in->sensor_off, faStatusOnOff(in->lcd_ok),
               in->lcd_addr, (unsigned long)in->uptime_s,
               faModeKeyFor(in->mode), in->delay_s,
               faStatusBootKey(in->boot_phase), in->i2c_devices,
               faNetStateKey((FaNetState)in->net_state),
               faStatusOnOff(in->ota_enabled),
               faStatusOnOff(in->mqtt_enabled), in->hist_len,
#if defined(FLOODALERT_MODE_4LEVEL)
               deviceIdSeg, in->water_level,
               faStatusOnOff(in->level_active[0]),
               faStatusOnOff(in->level_active[1]),
               faStatusOnOff(in->level_active[2]),
               faStatusOnOff(in->level_active[3]),
               faWaterLevelLabel(in->water_level), tsText, wifiSeg,
               firmwareEsc, ipSeg,
#endif
               aliasTail);
  if (n < 0 || (size_t)n >= size) return false;
  return true;
}

// Tampilan berhak (dashboard setelah enrolmen, MQTT): semua bidang.
static inline bool faStatusJsonRender(const FaStatusSnapshot *in, char *buf,
                                      size_t size, bool mqttExtras) {
  return faStatusJsonRenderScoped(in, buf, size, mqttExtras, true);
}

// Tampilan publik/tanpa autentikasi: payload sama tanpa identitas jaringan.
static inline bool faStatusJsonRenderPublic(const FaStatusSnapshot *in,
                                            char *buf, size_t size,
                                            bool mqttExtras) {
  return faStatusJsonRenderScoped(in, buf, size, mqttExtras, false);
}
