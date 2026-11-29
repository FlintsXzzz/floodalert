// logic.h - pure, host-testable logic for FLOODALERT.
//
// No Arduino dependencies: this header is included by FLOODALERT.ino (so the
// board and the host run the same code) and by tests/native (so the rules are
// covered by unit tests without hardware).

#pragma once

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Full scale of the ESP32 12-bit ADC feeding the water level sensor.
#define FA_ADC_MAX 4095

// A probe that is unplugged or shorted pins the ADC to either rail. A few LSB
// of slack tolerates ADC noise. This is a fault check, NOT a water threshold:
// water thresholds still come from calibration and live in the NVS.
#define FA_SENSOR_RAIL_LSB 8

// ESP32 ADC_11db usable input range per Espressif documentation is roughly
// 150 mV .. 3100 mV, not the full 0 .. 3300 mV rail. Override these two
// macros at build time if a board/attenuation calibration reports other ends.
#ifndef FA_ADC_MIN_MV
#define FA_ADC_MIN_MV 150
#endif
#ifndef FA_ADC_MAX_MV
#define FA_ADC_MAX_MV 3100
#endif

// Fallback broker until FLOODALERT_BROKER is configured.
#define FA_BROKER_PLACEHOLDER "GANTI_BROKER"

// Reconnect backoff ceiling (ms) so doubling never overflows.
#define FA_MQTT_BACKOFF_CAP_MS 30000UL

// Shared MQTT topic suffixes: single source of truth so the discovery config
// and the topic generators cannot drift apart.
#define FA_MQTT_TOPIC_STATE_SUFFIX "/state"
#define FA_MQTT_TOPIC_LWT_SUFFIX "/will"

// Mode encoding shared by the pure helpers and the persisted sketch config.
enum FaMode {
  FA_MODE_AUTO = 0,
  FA_MODE_SILENT = 1,
  FA_MODE_TEST = 2,
};

#define FA_MODE_COUNT 3

static_assert(FA_MODE_AUTO == 0 && FA_MODE_SILENT == 1 && FA_MODE_TEST == 2,
              "logic.h mode codes must stay AUTO=0, SILENT=1, TEST=2");

// MQTT topic kinds.
enum FaMqttTopicKind {
  FA_MQTT_TELE = 0,
  FA_MQTT_DISCOVERY = 1,
  FA_MQTT_LWT = 2,
};

// Clamp a raw ADC reading into 0..FA_ADC_MAX (12-bit range).
static inline int faClampAdc(int raw) {
  if (raw < 0) return 0;
  if (raw > FA_ADC_MAX) return FA_ADC_MAX;
  return raw;
}

// Median of up to the first 5 samples; removes single-sample outliers inside
// the window. It is not a substitute for sampling spread over time or for an
// input filter: samples taken microseconds apart cannot reject 50 Hz noise.
// n <= 0 returns 0; even n uses the upper middle element.
static inline int faMedian5(const int *samples, int n) {
  if (n <= 0 || samples == nullptr) return 0;
  if (n > 5) n = 5;
  int c[5];
  for (int i = 0; i < n; ++i) c[i] = samples[i];
  for (int i = 1; i < n; ++i) {
    const int v = c[i];
    int j = i - 1;
    while (j >= 0 && c[j] > v) {
      c[j + 1] = c[j];
      --j;
    }
    c[j + 1] = v;
  }
  return c[n / 2];
}

// Map a clamped ADC reading to volts against the reference (full-scale model).
static inline float faAdcToVolts(int raw, float vref) {
  return ((float)faClampAdc(raw) * vref) / (float)FA_ADC_MAX;
}

// Map a clamped reading using the usable ADC window, in millivolts. The result
// is informational (LCD/status/MQTT); decisions use raw counts from calibration.
static inline float faAdcToVoltsCalibrated(int raw, int minMv, int maxMv) {
  const int span = maxMv - minMv;
  if (span <= 0) return 0.0f;
  const float mv = (float)minMv +
      ((float)faClampAdc(raw) * (float)span) / (float)FA_ADC_MAX;
  return mv / 1000.0f;
}

// A reading pinned to either ADC rail means the probe is likely open or shorted.
static inline bool faSensorValid(int raw) {
  const int v = faClampAdc(raw);
  return v > FA_SENSOR_RAIL_LSB && v < (FA_ADC_MAX - FA_SENSOR_RAIL_LSB);
}

// Hijau hanya menyala bila benar-benar normal: tidak basah, tidak alarm, dan
// pembacaan sensor valid. Gangguan sensor menekan AMAN, bukan peringatan.
static inline bool faGreenAllowed(bool wet, bool alarmOn, bool sensorFault) {
  return !wet && !alarmOn && !sensorFault;
}

// Sensor polarity: some modules report LOW when wet, so invert maps raw ->
// FA_ADC_MAX - raw.
static inline int faApplySensorPolarity(int raw, bool invert) {
  const int v = faClampAdc(raw);
  return invert ? (FA_ADC_MAX - v) : v;
}

// Wet/dry decision with hysteresis. From dry, raw >= on means wet; once wet,
// raw < off means dry again (sticky until the off threshold clears).
static inline bool faWetDecision(int raw, int on, int off, bool wasWet) {
  const int level = wasWet ? off : on;
  return faClampAdc(raw) >= level;
}

// A threshold pair is valid when the hysteresis gap stays within 10..20% of
// SENSOR_ON, boundaries inclusive.
static inline bool faValidThreshold(int on, int off) {
  if (on <= 0) return false;
  const double gapPct = ((double)on - (double)off) * 100.0 / (double)on;
  return gapPct >= 10.0 - 1e-9 && gapPct <= 20.0 + 1e-9;
}

// Delay-off window bounds: 5..200 seconds.
static inline bool faValidDelaySeconds(int seconds) {
  return seconds >= 5 && seconds <= 200;
}

// Energy increment for one sample: V * I * dt, dt in ms, I in mA, result Wh.
static inline double faEnergyIncrementWh(float volts, float milliAmps, unsigned long dtMs) {
  return (double)volts * ((double)milliAmps / 1000.0) * ((double)dtMs / 3600000.0);
}

// Format a 48-bit MAC as 12 lowercase hex chars + NUL.
static inline bool faFormatMacToken(uint64_t mac, char *out, size_t size) {
  if (!out || size < 13u) return false;
  static const char kHex[] = "0123456789abcdef";
  for (int i = 11; i >= 0; --i) {
    out[i] = kHex[(unsigned)(mac & 0xFu)];
    mac >>= 4;
  }
  out[12] = '\0';
  return true;
}

// Constant-time, NULL-safe token comparison.
static inline bool faTokenEquals(const char *a, const char *b) {
  if (!a || !b) return false;
  size_t ia = 0;
  size_t ib = 0;
  unsigned char diff = 0;
  for (;;) {
    const char ca = a[ia];
    const char cb = b[ib];
    diff |= (unsigned char)(ca ^ cb);
    if (ca == '\0' && cb == '\0') break;
    if (ca != '\0') ++ia;
    if (cb != '\0') ++ib;
  }
  return diff == 0;
}

// Cookie values use only letters, digits, '_', '-' and '.'. Length 1..maxLen.
static inline bool faValidCookieValue(const char *value, size_t maxLen) {
  if (!value || maxLen == 0) return false;
  size_t n = 0;
  for (const char *p = value; *p; ++p) {
    const unsigned char c = (unsigned char)*p;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
    if (!ok) return false;
    if (++n > maxLen) return false;
  }
  return n >= 1;
}

// Extract cookie `name` from a Cookie header into out. Exact key match.
static inline bool faFindCookieValue(const char *header, const char *name, char *out, size_t size) {
  if (!header || !name || !out || size == 0) return false;
  size_t nameLen = 0;
  while (name[nameLen]) ++nameLen;
  if (nameLen == 0) return false;
  const char *p = header;
  while (*p) {
    while (*p == ' ' || *p == '\t' || *p == ';') ++p;
    if (!*p) break;
    const char *key = p;
    while (*p && *p != '=' && *p != ';') ++p;
    size_t keyLen = (size_t)(p - key);
    while (keyLen > 0 && key[keyLen - 1] == ' ') --keyLen;
    const char *value = NULL;
    if (*p == '=') {
      ++p;
      while (*p == ' ' || *p == '\t') ++p;
      value = p;
      while (*p && *p != ';') ++p;
    }
    if (value && keyLen == nameLen) {
      bool match = true;
      for (size_t i = 0; i < nameLen; ++i) {
        if (key[i] != name[i]) {
          match = false;
          break;
        }
      }
      if (match) {
        size_t valueLen = (size_t)(p - value);
        while (valueLen > 0 && (value[valueLen - 1] == ' ' || value[valueLen - 1] == '\t' || value[valueLen - 1] == '\r')) --valueLen;
        if (valueLen == 0 || valueLen >= size) return false;
        for (size_t i = 0; i < valueLen; ++i) out[i] = value[i];
        out[valueLen] = '\0';
        return true;
      }
    }
    if (*p == ';') ++p;
  }
  return false;
}

// Parse a mode string. Returns FA_MODE_AUTO/SILENT/TEST, or -1 when invalid.
static inline int faParseMode(const char *text) {
  if (!text) return -1;
  if (strcmp(text, "auto") == 0) return FA_MODE_AUTO;
  if (strcmp(text, "silent") == 0) return FA_MODE_SILENT;
  if (strcmp(text, "test") == 0) return FA_MODE_TEST;
  return -1;
}

// JSON/log key for a mode: "auto" | "silent" | "test".
static inline const char *faModeKeyFor(int mode) {
  if (mode == FA_MODE_SILENT) return "silent";
  if (mode == FA_MODE_TEST) return "test";
  return "auto";
}

// Next mode when the mode switch cycles: AUTO -> SILENT -> TEST -> AUTO.
static inline int faCycleModeValue(int mode) { return (mode + 1) % FA_MODE_COUNT; }

// MQTT broker is considered configured when set and not the placeholder.
static inline bool faMqttConfigured(const char *broker) {
  if (!broker || !*broker) return false;
  return strcmp(broker, FA_BROKER_PLACEHOLDER) != 0;
}

// Six hex digits (low 24 bits) of the MAC, NUL-terminated; caller buffer must
// hold at least 7 bytes.
static inline void faMqttDeviceId(uint64_t mac, char *out, size_t size) {
  if (!out || size < 7u) return;
  static const char kHex[] = "0123456789abcdef";
  for (int i = 5; i >= 0; --i) {
    out[i] = kHex[(unsigned)(mac & 0xFu)];
    mac >>= 4;
  }
  out[6] = '\0';
}

// True while the reconnect backoff window since the last attempt is over.
static inline bool faMqttShouldAttempt(uint32_t now, uint32_t last, uint32_t backoff) {
  return (now - last) >= backoff;
}

// Backoff starts at 2 s and doubles per failure, capped at FA_MQTT_BACKOFF_CAP_MS.
static inline uint32_t faMqttNextBackoffMs(unsigned int failures) {
  uint32_t delay = 2000u;
  for (unsigned int i = 0; i < failures && delay <= FA_MQTT_BACKOFF_CAP_MS; ++i) delay *= 2u;
  if (delay > FA_MQTT_BACKOFF_CAP_MS) delay = FA_MQTT_BACKOFF_CAP_MS;
  return delay;
}

// MQTT / Home Assistant discovery entity: id, name, device class, unit and a
// value template reading the device status payload.
struct FaMqttEntity {
  const char *id;
  const char *name;
  const char *deviceClass;
  const char *unit;
  const char *valueTemplate;
};

// The nine pinned FLOODALERT HA discovery entities.
static inline const FaMqttEntity *faMqttEntities(size_t *count) {
  static const FaMqttEntity kEntities[] = {
      {"alarm", "Alarm Banjir", "moisture", nullptr, "{{ value_json.alarm }}"},
      {"wet", "Ketinggian Air", "moisture", "%", "{{ value_json.wet }}"},
      {"sensor_raw", "Sensor Kadar", nullptr, nullptr, "{{ value_json.sensor_raw }}"},
      {"sensor_v", "Sensor Tegangan", nullptr, "V", "{{ value_json.sensor_v }}"},
      {"led_red", "LED Merah", nullptr, nullptr, "{{ value_json.led_red }}"},
      {"led_green", "LED Hijau", nullptr, nullptr, "{{ value_json.led_green }}"},
      {"buzzer", "Buzzer", nullptr, nullptr, "{{ value_json.buzzer }}"},
      {"power_mw", "Daya", "power", "W", "{{ value_json.power_mw / 1000 }}"},
      {"energy_wh", "Energi", "energy", "Wh", "{{ value_json.energy_wh }}"},
  };
  if (count) *count = sizeof(kEntities) / sizeof(kEntities[0]);
  return kEntities;
}

// Append `fmt` into buf at offset; returns the new offset or 0 on failure.
static inline size_t faAppendf(char *buf, size_t size, size_t offset, const char *fmt, ...) {
  if (!buf || !fmt || offset >= size) return 0;
  va_list ap;
  va_start(ap, fmt);
  const int w = vsnprintf(buf + offset, size - offset, fmt, ap);
  va_end(ap);
  if (w < 0 || (size_t)w >= size - offset) return 0;
  return offset + (size_t)w;
}

// Build one retained Home Assistant discovery config; returns its length or 0.
static inline size_t faBuildDiscoveryConfig(const FaMqttEntity *entity, const char *uniqueId, char *out, size_t size, const char *prefix = "floodalert") {
  if (!entity || !uniqueId || !out || size == 0 || !prefix) return 0;
  const char *node = uniqueId;
  size_t pos = 0;
  size_t n = faAppendf(out, size, pos,
      "{\"name\":\"%s\",\"unique_id\":\"%s_%s_%s\","
      "\"state_topic\":\"%s/%s%s\","
      "\"availability_topic\":\"%s/%s%s\","
      "\"expire_after\":60,"
      "\"json_attributes_topic\":\"%s/%s%s\"",
      entity->name, prefix, node, entity->id,
      prefix, node, FA_MQTT_TOPIC_STATE_SUFFIX,
      prefix, node, FA_MQTT_TOPIC_LWT_SUFFIX,
      prefix, node, FA_MQTT_TOPIC_STATE_SUFFIX);
  if (n == 0) return 0;
  pos = n;
  if (entity->deviceClass) {
    n = faAppendf(out, size, pos, ",\"device_class\":\"%s\"", entity->deviceClass);
    if (n == 0) return 0;
    pos = n;
  }
  if (entity->unit) {
    n = faAppendf(out, size, pos, ",\"unit_of_measurement\":\"%s\"", entity->unit);
    if (n == 0) return 0;
    pos = n;
  }
  n = faAppendf(out, size, pos,
      ",\"device\":{\"identifiers\":[\"%s_%s\"],\"name\":\"FLOODALERT %s\","
      "\"manufacturer\":\"FLOODALERT\",\"model\":\"FLOODALERT Water Level Alarm\","
      "\"sw_version\":\"2.0\",\"configuration_url\":\"http://floodalert.local/\"},"
      "\"origin\":{\"name\":\"FLOODALERT firmware\",\"sw\":\"2.0\","
      "\"url\":\"https://github.com/FlintsXzzz/floodalert\"}}",
      prefix, node, entity->id);
  if (n == 0) return 0;
  return n;
}

// MQTT topic for the requested kind. Defaults: prefix "floodalert",
// discoveryPrefix "homeassistant".
static inline bool faMqttTopic(int kind, const char *node, const char *id, char *out, size_t size, const char *prefix = "floodalert", const char *discoveryPrefix = "homeassistant") {
  if (!out || size == 0) return false;
  const char *p = prefix ? prefix : "floodalert";
  const char *dp = discoveryPrefix ? discoveryPrefix : "homeassistant";
  int w = 0;
  switch (kind) {
    case FA_MQTT_TELE:
      if (!node) return false;
      w = snprintf(out, size, "%s/%s%s", p, node, FA_MQTT_TOPIC_STATE_SUFFIX);
      break;
    case FA_MQTT_LWT:
      if (!node) return false;
      w = snprintf(out, size, "%s/%s%s", p, node, FA_MQTT_TOPIC_LWT_SUFFIX);
      break;
    case FA_MQTT_DISCOVERY:
      if (!node || !id) return false;
      w = snprintf(out, size, "%s/%s/%s/config", dp, node, id);
      break;
    default:
      return false;
  }
  return w > 0 && (size_t)w < size;
}
