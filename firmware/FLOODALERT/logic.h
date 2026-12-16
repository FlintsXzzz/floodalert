// logic.h - pure, host-testable logic for FLOODALERT.
//
// No Arduino dependencies: this header is included by FLOODALERT.ino (so the
// board and the host run the same code) and by tests/native (so the rules are
// covered by unit tests without hardware).

#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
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

// Fixed-size ring of recent ADC subsamples. The median is only exposed once
// the window is full: a partially filled buffer must never be mistaken for a
// valid reading, and no dynamic allocation is used. Reset happens at boot.
struct FaSampleWindow {
  int samples[5];
  int index;
  int count;
};

static inline void faSampleWindowReset(FaSampleWindow *w) {
  if (!w) return;
  w->index = 0;
  w->count = 0;
  for (int i = 0; i < 5; ++i) w->samples[i] = 0;
}

static inline void faSampleWindowPush(FaSampleWindow *w, int value) {
  if (!w) return;
  w->samples[w->index] = faClampAdc(value);
  w->index = (w->index + 1) % 5;
  if (w->count < 5) ++w->count;
}

static inline bool faSampleWindowReady(const FaSampleWindow *w) {
  return w != nullptr && w->count >= 5;
}

// Median of the full window, or 0 while the window is still filling.
static inline int faSampleWindowMedian(const FaSampleWindow *w) {
  if (!faSampleWindowReady(w)) return 0;
  return faMedian5(w->samples, 5);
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

// Sensor health as an explicit state. The transition has no memory: the
// current state is accepted for interface symmetry (and future debouncing)
// but the result depends only on the latest reading, exactly as the
// boolean predicate did before.
enum FaSensorState { FA_SENSOR_VALID, FA_SENSOR_FAULT };

static inline FaSensorState faNextSensorState(FaSensorState current, int raw) {
  (void)current;
  return faSensorValid(raw) ? FA_SENSOR_VALID : FA_SENSOR_FAULT;
}

static inline const char *faSensorStateKey(FaSensorState state) {
  return state == FA_SENSOR_VALID ? "valid" : "fault";
}

// Alarm hold as an explicit state. ACTIVE means the trigger (wet now, or
// TEST mode) is present; HOLD is the projection of the latched alarm while
// the trigger is gone but the hold delay has not elapsed; IDLE otherwise.
// The caller derives alarmOn from state != IDLE, preserving the exact
// boolean semantics this replaces. Sensor fault is deliberately NOT an
// input: fault neither raises nor clears an alarm.
enum FaAlarmState { FA_ALARM_IDLE, FA_ALARM_ACTIVE, FA_ALARM_HOLD };

struct FaAlarmStateData {
  FaAlarmState state;
  unsigned long lastWetMs;
};

static inline FaAlarmStateData faNextAlarm(FaAlarmStateData current, bool wet,
                                           int mode, unsigned long delayS,
                                           unsigned long nowMs) {
  FaAlarmStateData next = current;
  if (wet) next.lastWetMs = nowMs;
  if (wet || mode == FA_MODE_TEST) {
    next.state = FA_ALARM_ACTIVE;
  } else if (current.state != FA_ALARM_IDLE) {
    // Truncate to 32 bits so host tests reproduce ESP32 millis() rollover.
    const unsigned long elapsed =
        (unsigned long)(uint32_t)(nowMs - next.lastWetMs);
    next.state = elapsed >= delayS * 1000UL ? FA_ALARM_IDLE : FA_ALARM_HOLD;
  } else {
    next.state = FA_ALARM_IDLE;
  }
  return next;
}

static inline const char *faAlarmStateKey(FaAlarmState state) {
  switch (state) {
    case FA_ALARM_ACTIVE: return "active";
    case FA_ALARM_HOLD: return "hold";
    default: return "idle";
  }
}

// Network bootstrap as an explicit state. Pure transition only: the caller
// owns WiFi.mode/begin, mDNS, AP startup, and the timeout clock. Once STA
// or AP is reached the state is terminal here (no roaming model), matching
// the previous behaviour. Connected takes precedence over timedOut,
// matching the previous if/else-if order in loop().
enum FaNetState { FA_NET_CONNECTING, FA_NET_STA, FA_NET_AP };

static inline FaNetState faNextNetState(FaNetState current, bool connected,
                                        bool timedOut) {
  if (current != FA_NET_CONNECTING) return current;
  if (connected) return FA_NET_STA;
  if (timedOut) return FA_NET_AP;
  return FA_NET_CONNECTING;
}

static inline const char *faNetStateKey(FaNetState state) {
  switch (state) {
    case FA_NET_STA: return "sta";
    case FA_NET_AP: return "ap";
    default: return "connecting";
  }
}

// Persistence cadence as an explicit state. Pure projection only: the
// caller owns Preferences, the persisted mirrors, and every NVS write.
// Dirty flags are recomputed from the caller's mirror comparison on each
// call (replace, not sticky), so a mirror updated by an immediate save
// outside this transition clears the projection on the next call. SAVING
// is transient: entering it records the save epoch and clears the flags;
// the following call with no changes reports CLEAN. Elapsed time is
// truncated to 32 bits so host tests reproduce ESP32 millis() rollover.
enum FaPersistState { FA_PERSIST_CLEAN, FA_PERSIST_DIRTY, FA_PERSIST_SAVING };

struct FaPersistStateData {
  FaPersistState state;
  bool dirtyOn;
  bool dirtyOff;
  bool dirtyDelay;
  bool dirtyMode;
  unsigned long lastSavedMs;
};

static inline FaPersistStateData faNextPersist(FaPersistStateData current,
                                               bool onChanged, bool offChanged,
                                               bool delayChanged,
                                               bool modeChanged,
                                               unsigned long nowMs,
                                               unsigned long saveMs) {
  FaPersistStateData next = current;
  next.dirtyOn = onChanged;
  next.dirtyOff = offChanged;
  next.dirtyDelay = delayChanged;
  next.dirtyMode = modeChanged;
  const bool anyDirty = onChanged || offChanged || delayChanged || modeChanged;
  const unsigned long elapsed =
      (unsigned long)(uint32_t)(nowMs - current.lastSavedMs);
  if (anyDirty && elapsed >= saveMs) {
    next.state = FA_PERSIST_SAVING;
    next.dirtyOn = false;
    next.dirtyOff = false;
    next.dirtyDelay = false;
    next.dirtyMode = false;
    next.lastSavedMs = nowMs;
  } else if (anyDirty) {
    next.state = FA_PERSIST_DIRTY;
  } else {
    next.state = FA_PERSIST_CLEAN;
  }
  return next;
}

static inline const char *faPersistStateKey(FaPersistState state) {
  switch (state) {
    case FA_PERSIST_DIRTY: return "dirty";
    case FA_PERSIST_SAVING: return "saving";
    default: return "clean";
  }
}

// Auth backoff projection. Pure: the caller owns the failure counter, the
// backoff computation (faAuthBackoffMs), and the blockedUntil timestamp.
// A recorded failure is visible here only as a blockedUntil in the future.
// Deadline comparison uses the signed 32-bit difference trick, truncated
// explicitly so host tests reproduce ESP32 millis() rollover; blockedUntil
// == 0 means no block is armed.
enum FaAuthState { FA_AUTH_OPEN, FA_AUTH_BLOCKED };

static inline FaAuthState faNextAuthState(FaAuthState current, bool authSuccess,
                                          unsigned long nowMs,
                                          unsigned long blockedUntilMs) {
  (void)current;
  if (authSuccess || blockedUntilMs == 0UL) return FA_AUTH_OPEN;
  return (int32_t)(uint32_t)(nowMs - blockedUntilMs) >= 0 ? FA_AUTH_OPEN
                                                          : FA_AUTH_BLOCKED;
}

static inline const char *faAuthStateKey(FaAuthState state) {
  return state == FA_AUTH_OPEN ? "open" : "blocked";
}

// OTA session as an explicit state, B-lite: the caller registers flag-only
// onStart/onEnd/onError callbacks (no onProgress, no percent model) and
// passes the consumed-once event flags here after handle() returns.
// Precedence when several flags arrive in one consumption: error wins,
// then end, then start; with no events the ERROR state stays latched
// until the next start event. This function does no I/O and clears
// nothing — the caller owns the flags.
enum FaOtaState { FA_OTA_DISABLED, FA_OTA_IDLE, FA_OTA_IN_PROGRESS, FA_OTA_ERROR };

static inline FaOtaState faNextOtaState(FaOtaState current, bool enabled,
                                        bool startEvent, bool endEvent,
                                        bool errorEvent) {
  if (!enabled) return FA_OTA_DISABLED;
  if (errorEvent) return FA_OTA_ERROR;
  if (endEvent) return FA_OTA_IDLE;
  if (startEvent) return FA_OTA_IN_PROGRESS;
  return current == FA_OTA_DISABLED ? FA_OTA_IDLE : current;
}

static inline const char *faOtaStateKey(FaOtaState state) {
  switch (state) {
    case FA_OTA_IDLE: return "idle";
    case FA_OTA_IN_PROGRESS: return "in_progress";
    case FA_OTA_ERROR: return "error";
    default: return "disabled";
  }
}

// MQTT session as an explicit state. Pure projection: the caller owns the
// client, the backoff window (faMqttShouldAttempt), and every publish.
// CONNECT is the transient intention to attempt a connection now;
// a lost connection with the backoff window already elapsed goes straight
// to CONNECT, preserving the previous same-loop reconnect attempt.
enum FaMqttState { FA_MQTT_OFF, FA_MQTT_BACKOFF, FA_MQTT_CONNECT, FA_MQTT_CONNECTED };

static inline FaMqttState faNextMqttState(FaMqttState current, bool enabled,
                                          bool configured, bool connected,
                                          bool backoffElapsed) {
  (void)current;
  if (!enabled || !configured) return FA_MQTT_OFF;
  if (connected) return FA_MQTT_CONNECTED;
  return backoffElapsed ? FA_MQTT_CONNECT : FA_MQTT_BACKOFF;
}

static inline const char *faMqttStateKey(FaMqttState state) {
  switch (state) {
    case FA_MQTT_BACKOFF: return "backoff";
    case FA_MQTT_CONNECT: return "connect";
    case FA_MQTT_CONNECTED: return "connected";
    default: return "off";
  }
}

// Kebijakan keluaran perangkat (M-01): satu tempat untuk seluruh keluaran
// merah/hijau/buzzer. Merah = alarm; hijau = benar-benar normal (tidak basah,
// tidak alarm, pembacaan sensor valid); buzzer = alarm dan mode bukan SILENT.
// Gangguan sensor menekan hijau, bukan peringatan.
struct FaOutputs {
  bool red;
  bool green;
  bool buzzer;
};

static inline FaOutputs faOutputPolicy(bool wet, bool alarm, int mode, bool sensorFault) {
  FaOutputs out;
  out.red = alarm;
  out.green = !wet && !alarm && !sensorFault;
  out.buzzer = alarm && mode != FA_MODE_SILENT;
  return out;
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
// SENSOR_ON, boundaries inclusive, and both values are inside the 12-bit ADC
// range. An `on` above FA_ADC_MAX would be accepted by the gap check but could
// never be reached, silently disabling flood detection.
static inline bool faValidThreshold(int on, int off) {
  if (on <= 0 || on > FA_ADC_MAX) return false;
  if (off < 0 || off >= on) return false;
  const double gapPct = ((double)on - (double)off) * 100.0 / (double)on;
  return gapPct >= 10.0 - 1e-9 && gapPct <= 20.0 + 1e-9;
}

// Delay-off window bounds: 5..200 seconds.
static inline bool faValidDelaySeconds(int seconds) {
  return seconds >= 5 && seconds <= 200;
}

// Parser integer ketat untuk argumen konfigurasi: tanda opsional tunggal lalu
// satu digit atau lebih, tanpa spasi/sampah lain. Overflow di luar rentang
// int ditolak saat akumulasi (tanpa UB); `out` hanya ditulis bila sukses.
static inline bool faParseStrictInt(const char *text, int *out) {
  if (!text || !out || !*text) return false;
  const char *p = text;
  bool negative = false;
  if (*p == '-' || *p == '+') {
    negative = (*p == '-');
    ++p;
  }
  if (!*p) return false;
  const unsigned long long limit =
      negative ? 2147483648ULL : 2147483647ULL;
  unsigned long long value = 0;
  for (; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    const unsigned long long digit = (unsigned long long)(*p - '0');
    if (value > (limit - digit) / 10ULL) return false;
    value = value * 10ULL + digit;
  }
  if (negative) {
    *out = (value == 2147483648ULL) ? INT_MIN : -(int)value;
  } else {
    *out = (int)value;
  }
  return true;
}

// Authentication backoff: two free attempts, then 1s, 2s, 4s ... capped at
// 60s. Returns the lockout window in milliseconds (0 = proceed now). A
// permanent lockout is avoided so a remote attacker cannot brick the device.
static inline unsigned long faAuthBackoffMs(int failures) {
  if (failures <= 2) return 0UL;
  const int shift = failures - 3;
  if (shift >= 6) return 60000UL;
  return 1000UL << shift;
}

// OTA password policy: 12..64 chars, at least three of four character
// classes, and not a single repeated character. Length alone is not enough.
static inline bool faValidOtaPass(const char *pass) {
  if (!pass) return false;
  const size_t n = strlen(pass);
  if (n < 12u || n > 64u) return false;
  bool lower = false, upper = false, digit = false, other = false;
  for (size_t i = 0; i < n; ++i) {
    const unsigned char c = (unsigned char)pass[i];
    if (c >= 'a' && c <= 'z') lower = true;
    else if (c >= 'A' && c <= 'Z') upper = true;
    else if (c >= '0' && c <= '9') digit = true;
    else other = true;
  }
  const int classes = (lower ? 1 : 0) + (upper ? 1 : 0) +
                      (digit ? 1 : 0) + (other ? 1 : 0);
  if (classes < 3) return false;
  for (size_t i = 1; i < n; ++i) {
    if (pass[i] != pass[0]) return true;
  }
  return false;
}

// Lowercase hex digits shared by the MAC token and MQTT device-id formatters.
static const char kHex[] = "0123456789abcdef";

// Format a 48-bit MAC as 12 lowercase hex chars + NUL.
static inline bool faFormatMacToken(uint64_t mac, char *out, size_t size) {
  if (!out || size < 13u) return false;
  for (int i = 11; i >= 0; --i) {
    out[i] = kHex[(unsigned)(mac & 0xFu)];
    mac >>= 4;
  }
  out[12] = '\0';
  return true;
}

// Maximum token length accepted by the cookie and by faTokenEquals(). A
// generated token is 32 lowercase hex chars (128 bits); a configured token may
// be up to 64 cookie-safe chars. Comparison always runs over the full width so
// the running time does not depend on where the first difference occurs.
#define FA_TOKEN_MAX_LEN 64u

// Constant-time (over FA_TOKEN_MAX_LEN bytes), NULL-safe token comparison.
// Empty tokens are never accepted. Inputs longer than FA_TOKEN_MAX_LEN are
// rejected after the fixed-width loop rather than silently truncated.
static inline bool faTokenEquals(const char *a, const char *b) {
  if (!a || !b || !*a || !*b) return false;
  size_t ia = 0;
  size_t ib = 0;
  unsigned char diff = 0;
  for (size_t i = 0; i < FA_TOKEN_MAX_LEN; ++i) {
    const char ca = a[ia];
    const char cb = b[ib];
    diff |= (unsigned char)(ca ^ cb);
    if (ca) ++ia;
    if (cb) ++ib;
  }
  return diff == 0 && a[ia] == '\0' && b[ib] == '\0';
}

// A configured FLOODALERT_TOKEN must be cookie-safe and at least 128 bits
// worth of hex (32 chars). Short/empty tokens are rejected at build time via
// static_assert in the sketch and here at runtime for host tests.
static inline bool faValidConfiguredToken(const char *token) {
  if (!token) return false;
  size_t n = 0;
  for (const char *p = token; *p; ++p) {
    const unsigned char c = (unsigned char)*p;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
    if (!ok) return false;
    if (++n > FA_TOKEN_MAX_LEN) return false;
  }
  return n >= 32u;
}

// AP fallback password policy: 8..63 printable ASCII, not all one character.
// Used only for the optional FLOODALERT_AP_PASS override; the normal path uses
// a fresh random password instead of any MAC-derived value.
static inline bool faValidApPass(const char *pass) {
  if (!pass) return false;
  size_t n = 0;
  bool differs = false;
  for (const char *p = pass; *p; ++p) {
    const unsigned char c = (unsigned char)*p;
    if (c < 0x20u || c > 0x7Eu) return false;
    if (n > 0 && c != (unsigned char)pass[0]) differs = true;
    if (++n > 63u) return false;
  }
  return n >= 8u && differs;
}

// Render n random bytes as 2*n lowercase hex chars plus NUL.
static inline bool faBytesToHex(const uint8_t *bytes, size_t n, char *out, size_t outSize) {
  if (!bytes || !out || outSize < 2u * n + 1u) return false;
  for (size_t i = 0; i < n; ++i) {
    out[2u * i] = kHex[(unsigned)(bytes[i] >> 4)];
    out[2u * i + 1u] = kHex[(unsigned)(bytes[i] & 0x0Fu)];
  }
  out[2u * n] = '\0';
  return true;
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

// MQTT / Home Assistant discovery entity: MQTT component platform, id, name,
// device class, unit, value template, payload on/off.
struct FaMqttEntity {
  const char *id;
  const char *component;
  const char *name;
  const char *deviceClass;
  const char *unit;
  const char *valueTemplate;
  const char *payloadOn;
  const char *payloadOff;
};

// The seven pinned FLOODALERT HA discovery entities. Binary sensors (alarm,
// wet, led_red, led_green, buzzer) use true/false payloads; plain sensors publish
// numeric values through the value template.
static inline const FaMqttEntity *faMqttEntities(size_t *count) {
  static const FaMqttEntity kEntities[] = {
      {"alarm", "binary_sensor", "Alarm Banjir", "moisture", nullptr, "{{ value_json.alarm }}", "true", "false"},
      {"wet", "binary_sensor", "Ketinggian Air", "moisture", nullptr, "{{ value_json.wet }}", "true", "false"},
      {"sensor_raw", "sensor", "Sensor Kadar", nullptr, nullptr, "{{ value_json.sensor_raw }}", nullptr, nullptr},
      {"sensor_v", "sensor", "Sensor Tegangan", nullptr, "V", "{{ value_json.sensor_v }}", nullptr, nullptr},
      {"led_red", "binary_sensor", "LED Merah", nullptr, nullptr, "{{ value_json.led_red }}", "true", "false"},
      {"led_green", "binary_sensor", "LED Hijau", nullptr, nullptr, "{{ value_json.led_green }}", "true", "false"},
      {"buzzer", "binary_sensor", "Buzzer", nullptr, nullptr, "{{ value_json.buzzer }}", "true", "false"},
  };
  if (count) *count = sizeof(kEntities) / sizeof(kEntities[0]);
  return kEntities;
}

// Append `fmt` into buf at offset. Returns the new offset on success (which
// legitimately equals `offset` when the formatted output is empty) or the
// distinct FA_APPEND_FAIL sentinel on truncation/encoding failure. Callers
// MUST compare against the sentinel, never against 0.
#define FA_APPEND_FAIL ((size_t)-1)
static inline size_t faAppendf(char *buf, size_t size, size_t offset, const char *fmt, ...) {
  if (!buf || !fmt || offset >= size) return FA_APPEND_FAIL;
  va_list ap;
  va_start(ap, fmt);
  const int w = vsnprintf(buf + offset, size - offset, fmt, ap);
  va_end(ap);
  if (w < 0 || (size_t)w >= size - offset) return FA_APPEND_FAIL;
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
  if (n == FA_APPEND_FAIL) return 0;
  pos = n;
  if (entity->payloadOn) {
    n = faAppendf(out, size, pos, ",\"payload_on\":\"%s\"", entity->payloadOn);
    if (n == FA_APPEND_FAIL) return 0;
    pos = n;
  }
  if (entity->payloadOff) {
    n = faAppendf(out, size, pos, ",\"payload_off\":\"%s\"", entity->payloadOff);
    if (n == FA_APPEND_FAIL) return 0;
    pos = n;
  }
  if (entity->deviceClass) {
    n = faAppendf(out, size, pos, ",\"device_class\":\"%s\"", entity->deviceClass);
    if (n == FA_APPEND_FAIL) return 0;
    pos = n;
  }
  if (entity->unit) {
    n = faAppendf(out, size, pos, ",\"unit_of_measurement\":\"%s\"", entity->unit);
    if (n == FA_APPEND_FAIL) return 0;
    pos = n;
  }
  n = faAppendf(out, size, pos,
      ",\"device\":{\"identifiers\":[\"%s_%s\"],\"name\":\"FLOODALERT %s\","
      "\"manufacturer\":\"FLOODALERT\",\"model\":\"FLOODALERT Water Level Alarm\","
      "\"sw_version\":\"v0.2.0\",\"configuration_url\":\"http://floodalert.local/\"},"
      "\"origin\":{\"name\":\"FLOODALERT firmware\",\"sw\":\"v0.2.0\","
      "\"url\":\"https://github.com/FlintsXzzz/floodalert\"}}",
      prefix, node, entity->id);
  if (n == FA_APPEND_FAIL) return 0;
  return n;
}

// MQTT topic for the requested kind. Defaults: prefix "floodalert",
// discoveryPrefix "homeassistant". DISCOVERY uses the HA contract
// <discovery_prefix>/<component>/<node>/<object>/config; TELE/LWT ignore the
// component and use the plain device topic.
static inline bool faMqttTopic(FaMqttTopicKind kind, const char *node, const char *id, const char *component, char *out, size_t size, const char *prefix = "floodalert", const char *discoveryPrefix = "homeassistant") {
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
      if (!node || !id || !component) return false;
      w = snprintf(out, size, "%s/%s/%s/%s/config", dp, component, node, id);
      break;
    default:
      return false;
  }
  return w > 0 && (size_t)w < size;
}

// --- Origin checking (CSRF hardening) -------------------------------------
// ESP32 WebServer exposes header("Origin") and header("Host"), but a plain
// `origin.endsWith(host)` accepts hostile suffixes such as
// "http://floodalert.evil.test" for host "floodalert". This helper accepts
// only an exact authority match with a supported scheme, so state-changing
// requests from another origin are rejected. Missing or malformed Origin is
// rejected for state-changing requests by the caller.
static inline char faAsciiLower(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static inline bool faAuthorityEqual(const char *a, size_t aLen, const char *b, size_t bLen) {
  if (!a || !b || aLen == 0 || aLen != bLen) return false;
  for (size_t i = 0; i < aLen; ++i) {
    if (faAsciiLower(a[i]) != faAsciiLower(b[i])) return false;
  }
  return true;
}

// Split an authority ("host" or "host:port") into its host and port parts.
// Returns false for empty authorities, userinfo ('@'), more than one ':'
// (IPv6 literals are not used by this dashboard), or non-numeric ports.
static inline bool faSplitAuthority(const char *authority, size_t len,
                                    const char **hostOut, size_t *hostLenOut,
                                    const char **portOut, size_t *portLenOut) {
  if (!authority || len == 0) return false;
  const char *colon = nullptr;
  size_t colonAt = 0;
  for (size_t i = 0; i < len; ++i) {
    char c = authority[i];
    if (c == '@') return false;
    if (c == ':') {
      if (colon) return false;
      colon = authority + i;
      colonAt = i;
    }
  }
  if (!colon) {
    *hostOut = authority; *hostLenOut = len;
    *portOut = nullptr; *portLenOut = 0;
    return true;
  }
  if (colonAt == 0 || colonAt + 1 >= len) return false;
  for (size_t i = colonAt + 1; i < len; ++i) {
    if (authority[i] < '0' || authority[i] > '9') return false;
  }
  *hostOut = authority; *hostLenOut = colonAt;
  *portOut = colon + 1; *portLenOut = len - colonAt - 1;
  return true;
}

// Strict decimal port parser: rejects empty input, non-digits, overlong
// strings (>5 digits), arithmetic overflow, port 0 and ports above 65535.
// Returns false on any invalid input; `out` is written only on success.
static inline bool faParsePort(const char *port, size_t len, unsigned *out) {
  if (!port || !out || len == 0 || len > 5u) return false;
  unsigned value = 0;
  for (size_t i = 0; i < len; ++i) {
    const char c = port[i];
    if (c < '0' || c > '9') return false;
    const unsigned digit = (unsigned)(c - '0');
    if (value > (65535u - digit) / 10u) return false;
    value = value * 10u + digit;
  }
  if (value == 0u || value > 65535u) return false;
  *out = value;
  return true;
}

// Compatibility wrapper: returns `fallback` for absent/invalid ports. Callers
// that must reject an explicit invalid port use faParsePort directly.
static inline unsigned faPortNumber(const char *port, size_t len, unsigned fallback) {
  unsigned value = 0;
  if (!faParsePort(port, len, &value)) return fallback;
  return value;
}

// Strict same-origin check for the local dashboard. `origin` must be exactly
// "http://" + Host or "https://" + Host, where Host may itself carry a port.
// https stays accepted defensively: a TLS-terminating proxy may front the
// device even though WebServer serves plain HTTP on port 80 (QUALITY-BAR).
static inline bool faOriginAllowed(const char *origin, const char *host) {
  if (!origin || !host) return false;
  const char *schemeEnd = strstr(origin, "://");
  if (!schemeEnd) return false;
  size_t schemeLen = (size_t)(schemeEnd - origin);
  bool http = (schemeLen == 4 && strncmp(origin, "http", 4) == 0);
  bool https = (schemeLen == 5 && strncmp(origin, "https", 5) == 0);
  if (!http && !https) return false;
  const char *authority = schemeEnd + 3;
  size_t authLen = strlen(authority);
  // Origin must be scheme + authority only: no path, query or fragment.
  for (size_t i = 0; i < authLen; ++i) {
    char c = authority[i];
    if (c == '/' || c == '?' || c == '#') return false;
  }
  const char *oHost, *oPort, *hHost, *hPort;
  size_t oHostLen, oPortLen, hHostLen, hPortLen;
  if (!faSplitAuthority(authority, authLen, &oHost, &oHostLen, &oPort, &oPortLen)) return false;
  // Host may arrive with a scheme if a proxy supplied it; strip defensively.
  const char *hostValue = host;
  const char *hScheme = strstr(host, "://");
  if (hScheme) hostValue = hScheme + 3;
  size_t hostLen = strlen(hostValue);
  if (!faSplitAuthority(hostValue, hostLen, &hHost, &hHostLen, &hPort, &hPortLen)) return false;
  if (!faAuthorityEqual(oHost, oHostLen, hHost, hHostLen)) return false;
  // An explicitly supplied port must be a valid 1..65535 decimal number: an
  // invalid port is rejected, never silently replaced by the scheme default.
  unsigned expectedPort = https ? 443u : 80u;
  unsigned actualPort = https ? 443u : 80u;
  if (hPortLen > 0 && !faParsePort(hPort, hPortLen, &expectedPort)) return false;
  if (oPortLen > 0 && !faParsePort(oPort, oPortLen, &actualPort)) return false;
  return expectedPort == actualPort;
}

// Enrolment token must come from the POST body only. WebServer merges URL
// query arguments into the same table as body arguments, so ?plain=<token>
// would otherwise satisfy hasArg("plain")/arg("plain"). Require a non-empty
// body, exactly one parsed argument, and that argument to be "plain".
static inline bool faEnrollBodyOnly(bool isPost, bool hasPlain, bool hasT,
                                    int argCount, bool firstArgPlain,
                                    bool bodyNonEmpty) {
  return isPost && bodyNonEmpty && hasPlain && !hasT && argCount == 1 &&
         firstArgPlain;
}

// --- history level --------------------------------------------------------
// Level 0..4 untuk satu baris riwayat. Mode 4-level meneruskan skala air
// elektroda yang sama dengan water_level di /api/status (sudah berhisteresis);
// mode satu-level hanya tahu basah/kering sehingga basah dipetakan ke L1 (batas
// bawah, sama dengan perilaku dashboard lama). Nilai di luar 0..4 dijepit.
static inline int faHistoryLevel(int waterLevel, bool wet) {
  if (waterLevel < 0) waterLevel = 0;
  if (waterLevel > 4) waterLevel = 4;
  if (waterLevel > 0) return waterLevel;
  return wet ? 1 : 0;
}

// --- LCD row formatting ---------------------------------------------------
// Copy at most `width` printable characters from src into dst and pad the
// remainder with spaces, then NUL-terminate. This guarantees that a shorter
// message cannot leave stale characters from a previous, longer message.
// dstSize must be at least width + 1 (20 columns => char line[21]).
static inline bool faPadRow(const char *src, char *dst, size_t dstSize, size_t width) {
  if (!dst || dstSize < width + 1 || width == 0) return false;
  size_t n = src ? strlen(src) : 0;
  if (n > width) n = width;
  for (size_t i = 0; i < n; ++i) dst[i] = src[i];
  for (size_t i = n; i < width; ++i) dst[i] = ' ';
  dst[width] = '\0';
  return true;
}

// --- LCD UI state machine (lapisan murni) ---------------------------------
// Urutan prioritas layar: alarm > sensor rusak > monitor > info > dekoratif.
// Semua keputusan di sini hanya untuk tampilan; alarm tetap diputuskan oleh
// faWetDecision/faOutputPolicy, bukan oleh LCD.
enum FaLcdState {
  FA_LCD_SPLASH,       // SCREEN 1: POWER ON (±1 s)
  FA_LCD_LOGO,         // SCREEN 2: ASCII LOGO (±1 s)
  FA_LCD_BOOT,         // SCREEN 3: INITIALIZATION
  FA_LCD_DIAGNOSTIC,   // SCREEN 4: HARDWARE CHECK
  FA_LCD_SENSOR_INIT,
  FA_LCD_READY,        // SCREEN 5: SYSTEM READY
  FA_LCD_MONITOR,
  FA_LCD_ALARM,
  FA_LCD_SENSOR_FAULT
};

// Timeline: POWER ON 1,0 s -> LOGO 1,0 s -> INIT 1,0 s -> CHECK 1,1 s
// -> READY 0,6 s -> MONITOR. FA_LCD_SPLASH_MS adalah jendela gabungan
// POWER ON + LOGO (2,0 s), bukan durasi satu layar saja.
static const unsigned long FA_LCD_POWER_ON_MS = 1000UL;
static const unsigned long FA_LCD_SPLASH_MS = 2000UL;
static const unsigned long FA_LCD_BOOT_MS = 1000UL;
static const unsigned long FA_LCD_DIAG_MS = 1100UL;
static const unsigned long FA_LCD_READY_MS = 600UL;
// Animasi spinner 4 frame; 150 ms/frame berada di rentang 120-250 ms.
static const unsigned long FA_LCD_SPINNER_MS = 150UL;
// Lebar bilah progres di dalam tanda kurung: [####..............].
static const unsigned char FA_LCD_BAR_WIDTH = 18;

// Frame spinner ASCII murni: | / - \ berulang. Rollover-safe karena hanya
// memakai pembagian bilangan unsigned.
static inline char faLcdSpinnerChar(unsigned long ms) {
  static const char kFrames[4] = {'|', '/', '-', '\\'};
  return kFrames[(ms / FA_LCD_SPINNER_MS) % 4UL];
}

// Bilah progres 20 karakter. Hanya `done` langkah nyata yang ditandai '#';
// sisanya '.' (indeterminate), sehingga tidak ada persentase palsu.
static inline void faLcdProgressBar(char *dst, size_t size, unsigned int done) {
  if (!dst || size < (size_t)FA_LCD_BAR_WIDTH + 3) return;
  if (done > FA_LCD_BAR_WIDTH) done = FA_LCD_BAR_WIDTH;
  dst[0] = '[';
  for (unsigned int i = 0; i < FA_LCD_BAR_WIDTH; ++i) dst[i + 1] = (i < done) ? '#' : '.';
  dst[FA_LCD_BAR_WIDTH + 1] = ']';
  dst[FA_LCD_BAR_WIDTH + 2] = '\0';
}

// Pilih layar aktif. `samplesSeen` berarti ADC sudah punya cukup sub-sampel
// untuk dinilai; `fault` berarti sensor benar-benar tidak valid.
static inline FaLcdState faLcdChooseState(bool alarm, bool fault, bool samplesSeen,
                                          bool setupDone, unsigned long elapsedMs) {
  if (alarm) return FA_LCD_ALARM;
  if (elapsedMs < FA_LCD_SPLASH_MS) {
    if (elapsedMs < FA_LCD_POWER_ON_MS) return FA_LCD_SPLASH;
    return FA_LCD_LOGO;
  }
  if (!setupDone) return FA_LCD_BOOT;
  if (elapsedMs < FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS) return FA_LCD_BOOT;
  if (!samplesSeen) return FA_LCD_SENSOR_INIT;
  if (fault) return FA_LCD_SENSOR_FAULT;
  if (elapsedMs < FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS + FA_LCD_DIAG_MS) {
    return FA_LCD_DIAGNOSTIC;
  }
  if (elapsedMs < FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS + FA_LCD_DIAG_MS + FA_LCD_READY_MS) {
    return FA_LCD_READY;
  }
  return FA_LCD_MONITOR;
}

// Layar yang masih beranimasi digambar dengan kadens cepat. READY ikut masuk
// agar jendela 600 ms tidak terlewat oleh jeda refresh 1000 ms.
static inline bool faLcdAnimating(FaLcdState state) {
  return state == FA_LCD_SPLASH || state == FA_LCD_LOGO ||
         state == FA_LCD_BOOT || state == FA_LCD_DIAGNOSTIC ||
         state == FA_LCD_READY;
}

// Nama layar untuk log Serial; bukan untuk LCD (LCD memakai baris ASCII).
static inline const char *faLcdStateKey(FaLcdState state) {
  switch (state) {
    case FA_LCD_SPLASH: return "power_on";
    case FA_LCD_LOGO: return "logo";
    case FA_LCD_BOOT: return "initialization";
    case FA_LCD_DIAGNOSTIC: return "hardware_check";
    case FA_LCD_SENSOR_INIT: return "sensor_init";
    case FA_LCD_READY: return "ready";
    case FA_LCD_MONITOR: return "monitor";
    case FA_LCD_ALARM: return "alarm";
    case FA_LCD_SENSOR_FAULT: return "sensor_fault";
  }
  return "monitor";
}

// Perpustakaan kecil seni ASCII 20x4. Semua karakter berada di rentang
// 0x20-0x7E dan tiap baris tepat 20 karakter; tidak ada CGRAM wajib.
enum FaLcdArt {
  FA_ART_WORDMARK,
  FA_ART_WAVE,
  FA_ART_RADAR,
  FA_ART_LOADING,
  FA_ART_SENSOR,
  FA_ART_WARNING,
  FA_ART_FAULT,
  FA_ART_EMERGENCY
};

// Ambil satu baris (0..3) dari satu frame (0/1). Artwork dipilih sesuai
// kebutuhan layar; frame 2 dipakai untuk animasi gelombang/radar/loading.
static inline const char *faLcdArtRow(FaLcdArt art, unsigned char frame, unsigned char row) {
  static const char kWord[4][21] = {
      "  ____  _     ___   ",
      " |  __|| |   / _ \\  ",
      " | |_  | |  | | | | ",
      " |_|   |_|  |_| |_| "};
  static const char kWave[2][4][21] = {
      {"  ~~~~    ~~~~      ", " ~~~~~~  ~~~~~~     ",
       "~~~~~~~~~~~~~~~~~~~~", "  ~~~~    ~~~~      "},
      {"    ~~~~    ~~~~    ", "  ~~~~~~  ~~~~~~    ",
       "~~~~~~~~~~~~~~~~~~~~", "    ~~~~    ~~~~    "}};
  static const char kRadar[2][4][21] = {
      {"      .             ", "   .  |  .          ",
       "----- + ----->      ", "   .  |  .          "},
      {"   .                ", "    . |             ",
       "----- + --->        ", "      |   .         "}};
  static const char kLoading[2][4][21] = {
      {"[>                  ", "[==>                ",
       "[====>              ", "[======>            "},
      {"[======>            ", "[====>              ",
       "[==>                ", "[>                  "}};
  static const char kSensor[2][4][21] = {
      {" SENSOR DETECTING   ", " |   |   |   |      ",
       " O---O---O---O      ", "  0    0    0       "},
      {" SENSOR DETECTED    ", " |   |   |   |      ",
       " O---O---O---O      ", "  X    X    X       "}};
  static const char kWarning[2][4][21] = {
      {" !  WARNING  !      ", "  !         !       ",
       "   !       !        ", "    !!! !!!         "},
      {" !  WARNING  !      ", "   !       !        ",
       "    !     !         ", "     !!! !          "}};
  static const char kFault[4][21] = {
      " !! SYSTEM FAULT !! ", " !                 !",
      " !  CHECK WIRING   !", " !!!!!!!!!!!!!!!!!  "};
  static const char kEmergency[4][21] = {
      " !!! EMERGENCY !!!  ", " ALARM  AIR TINGGI  ",
      " !!! WATER ALERT !! ", " BUZZER ON  EXIT!!  "};

  if (row > 3) return "";
  const unsigned char f = frame ? 1 : 0;
  switch (art) {
    case FA_ART_WORDMARK: return kWord[row];
    case FA_ART_WAVE: return kWave[f][row];
    case FA_ART_RADAR: return kRadar[f][row];
    case FA_ART_LOADING: return kLoading[f][row];
    case FA_ART_SENSOR: return kSensor[f][row];
    case FA_ART_WARNING: return kWarning[f][row];
    case FA_ART_FAULT: return kFault[row];
    case FA_ART_EMERGENCY: return kEmergency[row];
  }
  return "";
}
