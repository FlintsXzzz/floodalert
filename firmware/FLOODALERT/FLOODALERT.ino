// FLOODALERT - alat peraga peringatan ketinggian air (ESP32 DevKit).
// Satu tingkat peringatan: basah/kering. Ambang contoh HARUS dikalibrasi.
//
// Peta pin: GPIO34 = sensor air (ADC1, input-only, maks 3,3 V),
// GPIO26 = LED merah via 220 ohm, GPIO27 = LED hijau via 220 ohm,
// GPIO25 = buzzer (polaritas aktif harus diverifikasi), GPIO21/22 = I2C LCD.
// Gunakan satu sumber 5 V teratur; USB, 5 V dan 3V3 tidak boleh bersamaan.
// Mode 4-level hanya dengan flag build -DFLOODALERT_MODE_4LEVEL; ESP32 hanya membaca level, LED level digerakkan rangkaian transistor papan;
// titik sadap/polaritas/tegangan lihat konstanta PIN_LEVEL* (VERIFIKASI).

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include <esp_random.h>
#include <bootloader_random.h>
#include "logic.h"
#if defined(FLOODALERT_MODE_4LEVEL)
#include "logic4.h"
#endif
#include "web_ui.h"

// secrets.h harus lebih dulu: guard OTA/MQTT di bawah membaca define darinya.
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// Signed OTA is opt-in and needs BOTH flags. UPDATE_SIGN must be supplied as a
// build flag (-DUPDATE_SIGN) so the Update/ArduinoOTA libraries are compiled
// with their verifier implementations; defining it only in this sketch would
// leave those symbols unresolved at link time.
#if defined(FLOODALERT_OTA_SIGNED) && !defined(UPDATE_SIGN)
#error "FLOODALERT_OTA_SIGNED memerlukan build flag -DUPDATE_SIGN"
#endif

#if defined(FLOODALERT_OTA_PASS)
#include <ArduinoOTA.h>
#if defined(FLOODALERT_OTA_SIGNED) && __has_include("public_key.h")
// public_key.h is git-ignored and supplies the *public* verification key only:
// `extern const uint8_t PUBLIC_KEY[]; extern const size_t PUBLIC_KEY_LEN;`
// No production key is generated or shipped by this repository.
#include "public_key.h"
#define FA_OTA_HAS_PUBLIC_KEY 1
#endif
// Build-time length gate; character classes and non-repetition are checked at
// runtime by faValidOtaPass() in otaSetup().
static_assert(sizeof(FLOODALERT_OTA_PASS) - 1 >= 12u,
              "FLOODALERT_OTA_PASS minimal 12 karakter");
static_assert(sizeof(FLOODALERT_OTA_PASS) - 1 <= 64u,
              "FLOODALERT_OTA_PASS maksimal 64 karakter");
#endif

#if defined(FLOODALERT_TOKEN)
// A configured dashboard token must be cookie-safe and carry at least 128 bits.
static_assert(sizeof(FLOODALERT_TOKEN) - 1 >= 32u,
              "FLOODALERT_TOKEN minimal 32 karakter (128-bit)");
static_assert(sizeof(FLOODALERT_TOKEN) - 1 <= FA_TOKEN_MAX_LEN,
              "FLOODALERT_TOKEN maksimal 64 karakter");
#endif

#if defined(FLOODALERT_AP_PASS)
static_assert(sizeof(FLOODALERT_AP_PASS) - 1 >= 8u,
              "FLOODALERT_AP_PASS minimal 8 karakter");
static_assert(sizeof(FLOODALERT_AP_PASS) - 1 <= 63u,
              "FLOODALERT_AP_PASS maksimal 63 karakter");
#endif

#if !defined(FLOODALERT_ENABLE_MQTT)
static inline void mqttLoop() {}
#endif

#ifndef FLOODALERT_SSID
#define FLOODALERT_SSID ""
#endif
#ifndef FLOODALERT_PASS
#define FLOODALERT_PASS ""
#endif
#ifndef FLOODALERT_SENSOR_INVERT
#define FLOODALERT_SENSOR_INVERT false
#endif
// Buzzer dikonfirmasi tim sebagai milik hardware papan indikator (transistor):
// pada mode 4-level GPIO25 tidak pernah di-drive ESP32.
// Optional AP fallback password. When absent (or weak), a fresh random
// per-device password is generated, stored in NVS and shown on local Serial.
#ifndef FLOODALERT_AP_PASS
#define FLOODALERT_AP_PASS ""
#endif
// FLOODALERT_AUTH_PUBLIC_READS (when defined) makes /api/history, /api/export
// and /chart require the dashboard token. By default these read-only endpoints
// stay public, as before. FLOODALERT_COOKIE_SECURE adds the Secure cookie flag
// for deployments behind TLS; no HSTS/TLS claim is made by the firmware.

static const int PIN_SENSOR = 34;
static const int PIN_LED_RED = 26;
static const int PIN_LED_GREEN = 27;
static const int PIN_BUZZER = 25;
static const int PIN_SDA = 21;
static const int PIN_SCL = 22;

#if defined(FLOODALERT_MODE_4LEVEL)
// VERIFIKASI: sadapan sinyal diasumsikan dari kolektor transistor papan indikator
// (bukan elektroda/basis). Tegangan di GPIO wajib <= 3,3 V saat kering maupun basah;
// bila lebih, wajib pembagi tegangan sebelum pin. COM sensor dan pull eksternal
// GPIO34/35 (input-only, tanpa pull internal) belum terukur.
static const int PIN_LEVEL1 = 32;  // L1
static const int PIN_LEVEL2 = 33;  // L2
static const int PIN_LEVEL3 = 34;  // L3 (ADC GPIO34 nonaktif di mode ini)
static const int PIN_LEVEL4 = 35;  // L4
// VERIFIKASI: urutan/warna wiring nyata belum terkonfirmasi. Warna di sini
// (merah=GPIO33, hijau=GPIO32, kuning=GPIO35, strobo=GPIO34) bertentangan
// dengan tabel §7.1 docs/calibration.md (L2 kuning GPIO33, L4 merah GPIO35);
// jangan pilih salah satu sampai diukur (§7). Titik sink remap: (1) PIN_LEVEL*/
// LEVEL_PINS di firmware ini, (2) CHANNEL_GPIO di dashboard/src/domain/levels.ts;
// strobo mengikuti GPIO34 otomatis lewat derivasi, bukan indeks hardcoded.
static const int LEVEL_PINS[FA_LEVEL_COUNT] = {PIN_LEVEL1, PIN_LEVEL2, PIN_LEVEL3, PIN_LEVEL4};
// Fallback/default indeks strobo bila GPIO34 tidak ada di LEVEL_PINS;
// bukan sumber sinkronisasi (sink nyata: derivasi pin 34 oleh levelStrobeIndex()).
// VERIFIKASI: GPIO34 = LED strobo berkedip sendiri; kanal itu memakai
// jendela pulsa, bukan debounce biasa.
static const int LEVEL_STROBE_INDEX = 2;
#endif

static const uint8_t LCD_ADDR_PRIMARY = 0x27;
static const uint8_t LCD_ADDR_ALT = 0x3F;
static const int LCD_COLUMNS = 20;
static const int LCD_ROWS = 4;

static const unsigned long SENSOR_SAMPLE_MS = 500UL;
// Sub-sampel ADC diambil setiap 5 ms, bukan berturut-turut dalam mikrodetik.
// Tanpa delay() di loop().
static const unsigned long ADC_SUBSAMPLE_MS = 5UL;
#if defined(FLOODALERT_MODE_4LEVEL)
static const unsigned long LEVEL_SAMPLE_MS = 50UL;
static const unsigned int LEVEL_DEBOUNCE_NEED = 3u;
#endif
static const unsigned long LCD_REFRESH_MS = 1000UL;
// Splash/boot digambar lebih sering agar spinner terlihat halus (150 ms/frame).
static const unsigned long LCD_ANIM_MS = 150UL;
// Versi yang ditampilkan pada layar splash; samakan dengan rilis firmware.
static const char FA_VERSION[] = "v0.2.0";
static const unsigned long SAVE_MS = 60000UL;
static const unsigned long STA_TIMEOUT_MS = 20000UL;
static const unsigned long ACTION_GATE_MS = 300UL;
// Riwayat pembacaan sensor disimpan tiap 1 detik (60 sampel = 60 detik).
// Pengukuran daya/energi tidak lagi dilakukan firmware; lihat multimeter.
static const unsigned long HIST_SAMPLE_MS = 1000UL;
static const int HIST_LEN = 60;

// Contoh nilai, BUKAN hasil pengukuran. Kalibrasi dan simpan ke NVS.
static const int SENSOR_ON_EXAMPLE = 2600;
static const int SENSOR_OFF_EXAMPLE = 2210;  // selisih 15% dari SENSOR_ON
static const int DELAY_DEFAULT_S = 30;

static const char COOKIE_NAME[] = "floodalert_auth";
// Diperbesar untuk field 4-level (sensors/wifi/ip).
static const size_t STATUS_BUF = 2048;

enum NetState { NET_CONNECTING, NET_STA, NET_AP };
enum BootPhase { BOOT_WIFI, BOOT_I2C, BOOT_READY };

struct HistSample {
  unsigned long t_s;
  int raw;
  float volts;
  bool wet;
};

static WebServer server(80);
static Preferences prefs;
static LiquidCrystal_I2C *lcd = nullptr;

static NetState netState = NET_CONNECTING;
static BootPhase bootPhase = BOOT_WIFI;
static unsigned long bootMs = 0;
static char nodeId[7] = {0};
static char tokenValue[65] = {0};
// Buffer provisioning token lewat Serial lokal; hanya aktif saat token belum
// terdaftar. Isinya tidak pernah dicetak kembali oleh firmware.
static char serialProvisionBuf[65] = {0};
static size_t serialProvisionLen = 0;
static bool serialProvisionOverflow = false;
static char apSsid[32] = {0};
static char apPass[64] = {0};

static int sensorOn = SENSOR_ON_EXAMPLE;
static int sensorOff = SENSOR_OFF_EXAMPLE;
static int delayS = DELAY_DEFAULT_S;
static int mode = FA_MODE_AUTO;

static int raw = 0;
static float volts = 0.0f;
// Mulai dalam keadaan curiga: sebelum sampel pertama tiba, jangan tampilkan
// "AMAN" sebagai keadaan terverifikasi.
static bool sensorFault = true;
static FaSensorState sensorStateMachine = FA_SENSOR_FAULT;
static FaSensorState prevSensorStateMachine = FA_SENSOR_FAULT;
static bool wet = false;
static bool alarmOn = false;
static FaAlarmStateData alarmStateMachine = {FA_ALARM_IDLE, 0UL};
static FaAlarmState prevAlarmStateMachine = FA_ALARM_IDLE;
static bool redOn = false;
static bool greenOn = false;
static bool buzzerOn = false;
static unsigned long lastWetMs = 0;

static bool lcdOk = false;
static uint8_t lcdAddr = LCD_ADDR_PRIMARY;
static int i2cDevices = 0;
static bool otaEnabled = false;
static bool mqttEnabled = false;

static FaSampleWindow adcWindow;

#if defined(FLOODALERT_MODE_4LEVEL)
// Mode 4-level: empat input digital dibaca tiap 50 ms tanpa mengubah jalur ADC
// satu-level yang tetap dipakai bila flag tidak didefinisikan.
static FaDebouncer levelDeb[FA_LEVEL_COUNT];
static FaPulseWindow levelPulse;
// VERIFIKASI: sadapan kolektor aktif-LOW menurut asumsi brief; ukur tegangan
// kering/basah sebelum produksi, wajib pembagi bila >3,3 V.
static FaInputConfig levelCfg[FA_LEVEL_COUNT] = {{true}, {true}, {true}, {true}};
static FaLevelHysteresis levelHyst;
static bool levelActive[FA_LEVEL_COUNT] = {false, false, false, false};
static int levelWater = 0;
static unsigned long lastLevelMs = 0;
static bool levelReady = false;
static int levelStatus = FA_NORMAL;
#endif

// State layar LCD. Hanya memengaruhi tampilan; alarm tetap dari faOutputPolicy.
typedef FaLcdState LcdUiState;
static LcdUiState lcdState = FA_LCD_SPLASH;
static unsigned long lcdBootMs = 0;
static char lcdCache[LCD_ROWS][LCD_COLUMNS + 1];
static bool lcdCacheValid = false;
static HistSample hist[HIST_LEN];
static int histHead = 0;
static int histCount = 0;

// Bayangan nilai NVS: tulis hanya jika benar-benar berubah (pakai dirty check).
static int persistedOn = SENSOR_ON_EXAMPLE;
static int persistedOff = SENSOR_OFF_EXAMPLE;
static int persistedDelay = DELAY_DEFAULT_S;
static int persistedMode = FA_MODE_AUTO;

static unsigned long lastSubMs = 0;
static unsigned long lastSensorMs = 0;
static unsigned long lastHistMs = 0;
static unsigned long lastLcdMs = 0;
static unsigned long lastSaveMs = 0;
static FaPersistStateData persistMachine = {FA_PERSIST_CLEAN, false, false,
                                            false, false, 0UL};
static unsigned long lastActionMs = 0;

// Throttle autentikasi per alamat IP sumber (terpisah dari ACTION_GATE_MS).
// Tabel terbatas: satu klien yang salah tidak pernah memblokir admin di IP lain.
#define FA_AUTH_IP_SLOTS 4
struct FaAuthSlot {
  uint32_t ip;              // 0 = slot kosong
  unsigned int failures;
  unsigned long blockedUntilMs;
};
static FaAuthSlot authSlots[FA_AUTH_IP_SLOTS];
static bool tokenEnrolled = false;

// Draw random bytes only while the entropy source is explicitly enabled, and
// disable it again before WiFi/ADC are initialised (Espressif requirement).
// Never fall back to a MAC-derived or fixed value.
static void faSecureRandom(void *buf, size_t len) {
  bootloader_random_enable();
  esp_fill_random(buf, len);
  bootloader_random_disable();
}

static const char *onOff(bool value) { return value ? "true" : "false"; }
static const char *netKey() {
  if (netState == NET_STA) return "sta";
  if (netState == NET_AP) return "ap";
  return "connecting";
}
static const char *bootKey() {
  if (bootPhase == BOOT_READY) return "ready";
  if (bootPhase == BOOT_I2C) return "i2c";
  return "wifi";
}

// mDNS perlu didaftarkan ulang setiap perpindahan AP/STA supaya nama tetap
// terlihat dari komputer setelah jaringan berubah.
static void registerMdns() {
  MDNS.end();
  if (MDNS.begin("floodalert")) {
#if defined(FLOODALERT_OTA_PASS)
    // MDNS.end() menghapus layanan _arduinoota yang didaftarkan ArduinoOTA.begin().
    if (otaEnabled) MDNS.enableArduino(8266, true);
#endif
    Serial.println("mDNS: floodalert.local");
  }
}

// B-lite OTA events: callbacks only set flags; otaHandle() consumes them
// after ArduinoOTA.handle() returns. No Serial/delay/network in callbacks,
// and no onProgress (no percent model).
static FaOtaState otaState = FA_OTA_DISABLED;
static bool otaStartEvent = false;
static bool otaEndEvent = false;
static bool otaErrorEvent = false;
static void otaOnStart() { otaStartEvent = true; }
static void otaOnEnd() { otaEndEvent = true; }
// onError is registered as a lambda in otaSetup(): a named function taking
// ota_error_t breaks arduino-cli, whose ino2cpp hoists the prototype above
// the ArduinoOTA.h include where the type is not yet declared.

static void otaSetup() {
#if defined(FLOODALERT_OTA_PASS)
  if (!faValidOtaPass(FLOODALERT_OTA_PASS)) {
    Serial.println("OTA tidak aktif: sandi lemah (min 12 karakter, >=3 kelas, bukan char tunggal)");
    return;
  }
  if (strcmp(FLOODALERT_OTA_PASS, tokenValue) == 0) {
    Serial.println("OTA tidak aktif: sandi sama dengan token dashboard");
    return;
  }
#if defined(FLOODALERT_OTA_SIGNED) && !defined(FA_OTA_HAS_PUBLIC_KEY)
  // Fail closed: signed OTA without a public key is not OTA at all.
  Serial.println("OTA tidak aktif: FLOODALERT_OTA_SIGNED tanpa public_key.h");
  return;
#endif
  ArduinoOTA.setPort(8266);  // bawaan core adalah 3232; kontrak memakai 8266
  ArduinoOTA.setHostname("floodalert");
  ArduinoOTA.setPassword(FLOODALERT_OTA_PASS);
#if defined(FLOODALERT_OTA_SIGNED)
  // Verify the firmware signature before flashing. Password protection alone
  // gives integrity against corruption, NOT authenticity of the sender.
  static UpdaterRSAVerifier faOtaVerifier(PUBLIC_KEY, PUBLIC_KEY_LEN, HASH_SHA256);
  ArduinoOTA.setSignature(&faOtaVerifier);
  Serial.println("OTA: verifikasi tanda tangan aktif");
#else
  Serial.println("OTA: sandi saja, tanpa tanda tangan (integritas != autentisitas)");
#endif
  ArduinoOTA.onStart(otaOnStart);
  ArduinoOTA.onEnd(otaOnEnd);
  ArduinoOTA.onError([](ota_error_t) { otaErrorEvent = true; });
  // ArduinoOTA.begin() mendaftarkan _arduinoota ke mDNS yang sudah aktif.
  // registerMdns() memanggil MDNS.end(), jadi layanan dipasang KEMBALI di sana
  // hanya setelah otaEnabled bernilai true (lihat registerMdns()).
  ArduinoOTA.begin();
  otaEnabled = true;
  Serial.println("OTA aktif: floodalert.local:8266");
#else
  Serial.println("OTA tidak dikompilasi (FLOODALERT_OTA_PASS tidak didefinisikan)");
#endif
}

static void otaHandle() {
#if defined(FLOODALERT_OTA_PASS)
  static FaOtaState prevOtaState = FA_OTA_DISABLED;
  if (otaEnabled) ArduinoOTA.handle();
  otaState = faNextOtaState(otaState, otaEnabled, otaStartEvent, otaEndEvent,
                            otaErrorEvent);
  if (otaState != prevOtaState) {
    Serial.print("STATE ota=");
    Serial.println(faOtaStateKey(otaState));
    prevOtaState = otaState;
  }
  otaStartEvent = false;
  otaEndEvent = false;
  otaErrorEvent = false;
#endif
}

static void sendHeaders() {
  server.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; "
                    "script-src 'unsafe-inline'; connect-src 'self'; "
                    "frame-ancestors 'none'");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Cache-Control", "no-store");
}

// Alamat IP klien dipakai sebagai kunci throttle agar satu penyerang tidak
// pernah memblokir sesi admin dari IP lain (tidak ada global lockout).
static uint32_t faClientIp() {
  return (uint32_t)server.client().remoteIP();
}

// Return a slot index (or -1) so the auto-generated Arduino prototype stays
// independent of the FaAuthSlot type declared above.
static int authSlotFor(uint32_t ip, bool create) {
  for (int i = 0; i < FA_AUTH_IP_SLOTS; ++i) {
    if (authSlots[i].ip == ip && ip != 0u) return i;
  }
  if (!create) return -1;
  // Prefer an empty slot; otherwise evict the entry whose block expires first.
  int victim = 0;
  for (int i = 0; i < FA_AUTH_IP_SLOTS; ++i) {
    if (authSlots[i].ip == 0u) {
      authSlots[i] = FaAuthSlot{ip, 0u, 0UL};
      return i;
    }
    if ((long)(authSlots[i].blockedUntilMs - authSlots[victim].blockedUntilMs) < 0) {
      victim = i;
    }
  }
  authSlots[victim] = FaAuthSlot{ip, 0u, 0UL};
  return victim;
}

static bool authAllowedNow(uint32_t ip) {
  const int idx = authSlotFor(ip, false);
  const unsigned long until = (idx < 0) ? 0UL : authSlots[idx].blockedUntilMs;
  static FaAuthState prevAuthState = FA_AUTH_OPEN;
  const FaAuthState nextAuth =
      faNextAuthState(until ? FA_AUTH_BLOCKED : FA_AUTH_OPEN, false, millis(), until);
  if (nextAuth != prevAuthState) {
    Serial.print("STATE auth=");
    Serial.println(faAuthStateKey(nextAuth));
    prevAuthState = nextAuth;
  }
  return nextAuth == FA_AUTH_OPEN;
}

static void authNoteFailure(uint32_t ip) {
  const int idx = authSlotFor(ip, true);
  if (idx < 0) return;
  if (authSlots[idx].failures < 1000u) ++authSlots[idx].failures;
  const unsigned long backoff = faAuthBackoffMs((int)authSlots[idx].failures);
  authSlots[idx].blockedUntilMs = (backoff == 0) ? 0UL : (millis() + backoff);
}

static void authNoteSuccess(uint32_t ip) {
  const int idx = authSlotFor(ip, false);
  if (idx < 0) return;
  authSlots[idx].failures = 0;
  authSlots[idx].blockedUntilMs = 0;
}

static void sendAuthThrottled(uint32_t ip) {
  unsigned long waitS = 1;
  const int idx = authSlotFor(ip, false);
  if (idx >= 0) {
    const long remaining = (long)(authSlots[idx].blockedUntilMs - millis());
    if (remaining > 0) waitS = ((unsigned long)remaining + 999UL) / 1000UL;
  }
  char retry[12];
  snprintf(retry, sizeof(retry), "%lu", waitS);
  server.sendHeader("Retry-After", retry);
  sendHeaders();
  server.send(429, "text/plain; charset=utf-8", "Terlalu banyak percobaan");
}

static bool authorized() {
  const uint32_t ip = faClientIp();
  if (!tokenEnrolled) {
    // A token that was never enrolled must never bypass authorization.
    sendHeaders();
    server.send(401, "text/plain; charset=utf-8", "Token belum terdaftar");
    return false;
  }
  if (!authAllowedNow(ip)) {
    sendAuthThrottled(ip);
    return false;
  }
  char cookie[65];
  if (!faFindCookieValue(server.header("Cookie").c_str(), COOKIE_NAME,
                         cookie, sizeof(cookie)) ||
      !faValidCookieValue(cookie, sizeof(cookie) - 1) ||
      !faTokenEquals(cookie, tokenValue)) {
    authNoteFailure(ip);
    sendHeaders();
    server.send(401, "text/plain; charset=utf-8", "Token tidak valid");
    return false;
  }
  authNoteSuccess(ip);
  return true;
}

// Gate dipasang SETELAH validasi argumen: input buruk tidak memakan slot.
static bool actionAllowed() {
  const unsigned long now = millis();
  if (lastActionMs != 0 && now - lastActionMs < ACTION_GATE_MS) {
    server.sendHeader("Retry-After", "1");
    sendHeaders();
    server.send(429, "text/plain; charset=utf-8", "Terlalu cepat");
    return false;
  }
  lastActionMs = now;
  return true;
}

// Every NVS write is checked; a failure is logged and reported, never treated
// as a silent success. The in-memory shadow is updated only after a confirmed
// write so a subsequent save retries the failed key.
static bool persistState() {
  bool ok = true;
  if (sensorOn != persistedOn) {
    if (prefs.putInt("sensor_on", sensorOn) == sizeof(int)) {
      persistedOn = sensorOn;
    } else {
      ok = false; Serial.println("NVS: gagal menulis sensor_on");
    }
  }
  if (sensorOff != persistedOff) {
    if (prefs.putInt("sensor_off", sensorOff) == sizeof(int)) {
      persistedOff = sensorOff;
    } else {
      ok = false; Serial.println("NVS: gagal menulis sensor_off");
    }
  }
  if (delayS != persistedDelay) {
    if (prefs.putInt("delay_s", delayS) == sizeof(int)) {
      persistedDelay = delayS;
    } else {
      ok = false; Serial.println("NVS: gagal menulis delay_s");
    }
  }
  if (mode != persistedMode) {
    if (prefs.putInt("mode", mode) == sizeof(int)) {
      persistedMode = mode;
    } else {
      ok = false; Serial.println("NVS: gagal menulis mode");
    }
  }
  return ok;
}

// Provisioning token dashboard lewat konsol Serial lokal (akses fisik).
// Firmware TIDAK mencetak token: operator mengetik token 32-64 karakter lalu
// Enter; token hanya ditulis ke NVS. Non-blok: dipanggil tiap iterasi loop()
// dan hanya aktif selama token belum terdaftar.
static void pollSerialProvisioning() {
  if (tokenEnrolled) {
    serialProvisionLen = 0;
    serialProvisionOverflow = false;
    memset(serialProvisionBuf, 0, sizeof(serialProvisionBuf));
    return;
  }
  while (Serial.available() > 0) {
    const int ch = Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') {
      serialProvisionBuf[serialProvisionLen] = '\0';
      const bool valid = !serialProvisionOverflow &&
          faValidConfiguredToken(serialProvisionBuf) &&
          faValidCookieValue(serialProvisionBuf, 64);
      if (!valid) {
        Serial.println("Provisioning Serial ditolak: token harus 32-64 karakter cookie-aman");
      } else if (prefs.putString("token", serialProvisionBuf) != strlen(serialProvisionBuf)) {
        Serial.println("NVS: gagal menulis token provisioning");
      } else {
        snprintf(tokenValue, sizeof(tokenValue), "%s", serialProvisionBuf);
        if (prefs.putBool("enrolled", true) != 1) {
          Serial.println("NVS: gagal menulis status enrolled; enrolmen web dapat dicoba lagi");
        } else {
          tokenEnrolled = true;
          Serial.println("Provisioning Serial selesai; token terdaftar");
        }
      }
      memset(serialProvisionBuf, 0, sizeof(serialProvisionBuf));
      serialProvisionLen = 0;
      serialProvisionOverflow = false;
      continue;
    }
    if (ch == 8 || ch == 127) {
      if (serialProvisionLen > 0) {
        --serialProvisionLen;
        serialProvisionBuf[serialProvisionLen] = '\0';
      }
      serialProvisionOverflow = false;
      continue;
    }
    if (serialProvisionLen < sizeof(serialProvisionBuf) - 1) {
      serialProvisionBuf[serialProvisionLen++] = (char)ch;
      serialProvisionBuf[serialProvisionLen] = '\0';
    } else {
      serialProvisionOverflow = true;
    }
  }
}

// Dipakai HANYA oleh route mutasi (enrolmen/config/override). Origin yang
// hilang DITOLAK: ini mencegah CSRF dari form lintas-asal yang tidak mengirim
// header Origin. Permintaan baca (/api/status, /api/history, /chart, /) tidak
// memanggil helper ini dan tetap tidak terpengaruh.
static bool originAllowed() {
  if (!server.hasHeader("Origin")) return false;
  return faOriginAllowed(server.header("Origin").c_str(), server.header("Host").c_str());
}

// Read-only endpoints stay public by default. Defining
// FLOODALERT_AUTH_PUBLIC_READS protects them with the same dashboard token.
static bool publicReadsAllowed() {
#if defined(FLOODALERT_AUTH_PUBLIC_READS)
  return authorized();
#else
  return true;
#endif
}

static void handleRoot() {
  // Enrolmen hanya lewat badan POST polos (arg "plain"): token tidak boleh
  // datang dari query URL (arg t) karena WebServer menggabungkan query dan
  // badan form, dan URL tertinggal di riwayat/log. Badan polos tidak masuk URL.
  if (server.method() == HTTP_POST && server.hasArg("plain") &&
      !server.hasArg("t")) {
    const uint32_t ip = faClientIp();
    // Mutasi (termasuk enrolmen) WAJIB mengirim Origin yang cocok persis dengan
    // Host. Klien baris perintah harus menyertakan header Origin yang sah;
    // ketiadaan Origin tidak lagi diterima.
    if (!originAllowed()) {
      sendHeaders();
      server.send(403, "text/plain; charset=utf-8", "Origin ditolak");
      return;
    }
    if (!authAllowedNow(ip)) {
      sendAuthThrottled(ip);
      return;
    }
    String presented = server.arg("plain");
    presented.trim();
    if (faValidCookieValue(presented.c_str(), 64) &&
        faTokenEquals(presented.c_str(), tokenValue)) {
      if (prefs.putBool("enrolled", true) != 1) {
        Serial.println("NVS: gagal menulis status enrolled");
        sendHeaders();
        server.send(503, "text/plain; charset=utf-8", "Gagal menyimpan enrolmen");
        return;
      }
      authNoteSuccess(ip);
      tokenEnrolled = true;
      char header[160];
#if defined(FLOODALERT_COOKIE_SECURE)
      // Secure hanya untuk deployment di balik TLS; default LAN HTTP tidak
      // memakainya agar cookie tetap terkirim. Firmware tidak mengklaim HSTS.
      snprintf(header, sizeof(header),
               "%s=%s; HttpOnly; SameSite=Strict; Path=/; Secure",
               COOKIE_NAME, presented.c_str());
#else
      snprintf(header, sizeof(header),
               "%s=%s; HttpOnly; SameSite=Strict; Path=/",
               COOKIE_NAME, presented.c_str());
#endif
      server.sendHeader("Set-Cookie", header);
      server.sendHeader("Location", "/");
      sendHeaders();
      server.send(302, "text/plain; charset=utf-8", "Token tersimpan");
      return;
    }
    authNoteFailure(ip);
  }
  sendHeaders();
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

// Builder status untuk /api/status (tanpa alias MQTT) dan payload MQTT (dengan
// alias). Mengembalikan false bila buffer terpotong; pemanggil harus menangani
// kegagalan itu. Satu snprintf, satu pembentukan, tanpa operasi potong-string.
static bool buildStatusJson(char *buf, size_t size, bool mqttExtras) {
  // Alias MQTT disusun lebih dulu supaya snprintf utama menerima tepat satu
  // argumen untuk %s tail (menghindari -Wformat-extra-args).
  char aliasTail[48];
  if (mqttExtras) {
    snprintf(aliasTail, sizeof(aliasTail), ",\"led_red\":%s,\"led_green\":%s",
             onOff(redOn), onOff(greenOn));
  } else {
    aliasTail[0] = '\0';
  }
#if defined(FLOODALERT_MODE_4LEVEL)
  // VERIFIKASI: belum ada RTC/NTP; timestamp = detik sejak boot sebagai string.
  char tsText[24];
  snprintf(tsText, sizeof(tsText), "%lu", (unsigned long)(millis() / 1000UL));
  char wifiSsid[64] = {0};
  char ipText[64] = {0};
  const char *wifiMode = "unknown";
  int wifiRssi = 0;
  if (netState == NET_STA) {
    wifiMode = "sta";
    snprintf(wifiSsid, sizeof(wifiSsid), "%s", WiFi.SSID().c_str());
    snprintf(ipText, sizeof(ipText), "%s", WiFi.localIP().toString().c_str());
    wifiRssi = WiFi.RSSI();
  } else if (netState == NET_AP) {
    wifiMode = "ap";
    snprintf(wifiSsid, sizeof(wifiSsid), "%s", apSsid);
    snprintf(ipText, sizeof(ipText), "%s", WiFi.softAPIP().toString().c_str());
  }
#endif
  const int n = snprintf(buf, size,
      "{\"sensor_raw\":%d,\"sensor_v\":%.3f,\"wet\":%s,\"alarm\":%s,"
      "\"sensor_fault\":%s,\"led\":%s,\"buzzer\":%s,"
      "\"sensor_on\":%d,\"sensor_off\":%d,"
      "\"lcd\":%s,\"lcd_addr\":\"0x%02X\",\"uptime_s\":%lu,"
      "\"mode\":\"%s\",\"delay_s\":%d,"
      "\"boot_phase\":\"%s\",\"i2c_devices\":%d,\"wifi_state\":\"%s\","
      "\"ota_enabled\":%s,\"mqtt_enabled\":%s,"
      "\"hist_len\":%d"
#if defined(FLOODALERT_MODE_4LEVEL)
      ",\"device_id\":\"%s\",\"online\":true,\"water_level\":%d,"
      "\"sensors\":{\"level_1\":%s,\"level_2\":%s,\"level_3\":%s,\"level_4\":%s},"
      "\"status\":\"%s\",\"timestamp\":\"%s\","
      "\"wifi\":{\"mode\":\"%s\",\"ssid\":\"%s\",\"rssi\":%d},"
      "\"firmware\":\"%s\",\"ip\":\"%s\""
#endif
      "%s}",
      raw, volts, onOff(wet), onOff(alarmOn), onOff(sensorFault),
      onOff(redOn), onOff(buzzerOn), sensorOn, sensorOff,
      onOff(lcdOk), lcdAddr, millis() / 1000UL,
      faModeKeyFor(mode), delayS, bootKey(), i2cDevices, netKey(),
      onOff(otaEnabled), onOff(mqttEnabled), histCount,
#if defined(FLOODALERT_MODE_4LEVEL)
      nodeId, levelWater,
      onOff(levelActive[0]), onOff(levelActive[1]),
      onOff(levelActive[2]), onOff(levelActive[3]),
      faWaterLevelLabel(levelWater), tsText,
      wifiMode, wifiSsid, wifiRssi, FA_VERSION, ipText,
#endif
      aliasTail);
  if (n < 0 || (size_t)n >= size) return false;
  return true;
}

static void handleStatus() {
  static char body[STATUS_BUF];
  if (!buildStatusJson(body, sizeof(body), false)) {
    sendHeaders();
    server.send(500, "text/plain; charset=utf-8", "Gagal menyusun status");
    return;
  }
  sendHeaders();
  server.send(200, "application/json", body);
}

// Indeks elemen riwayat pada ring buffer: urutan atas saat belum penuh,
// geser lewat head setelah penuh.
static int histAt(int i) {
  return (histCount < HIST_LEN) ? i : (histHead + i) % HIST_LEN;
}

static void handleHistory() {
  if (!publicReadsAllowed()) return;
  sendHeaders();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");
  for (int i = 0; i < histCount; ++i) {
    const int idx = histAt(i);
    char row[96];
    snprintf(row, sizeof(row), "%s{\"t\":%lu,\"raw\":%d,\"v\":%.3f,\"wet\":%s}",
             i ? "," : "", hist[idx].t_s, hist[idx].raw, hist[idx].volts,
             onOff(hist[idx].wet));
    server.sendContent(row);
  }
  server.sendContent("]");
}

static void handleExport() {
  if (!publicReadsAllowed()) return;
  sendHeaders();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/csv; charset=utf-8", "");
  server.sendContent("t,raw,v,wet\n");
  for (int i = 0; i < histCount; ++i) {
    const int idx = histAt(i);
    char row[80];
    snprintf(row, sizeof(row), "%lu,%d,%.3f,%s\n", hist[idx].t_s,
             hist[idx].raw, hist[idx].volts, onOff(hist[idx].wet));
    server.sendContent(row);
  }
}

static void handleChart() {
  if (!publicReadsAllowed()) return;
  sendHeaders();
  server.send_P(200, "text/html; charset=utf-8", CHART_HTML);
}

static void handleConfigReadback() {
  char body[160];
  snprintf(body, sizeof(body),
           "{\"delay_s\":%d,\"sensor_on\":%d,\"sensor_off\":%d,\"mode\":\"%s\"}",
           delayS, sensorOn, sensorOff, faModeKeyFor(mode));
  sendHeaders();
  server.send(200, "application/json", body);
}

static void handleConfig() {
  const bool hasArgs = server.hasArg("delay_s") || server.hasArg("sensor_on") ||
                       server.hasArg("sensor_off") || server.hasArg("mode");
  if (!hasArgs) {
    if (!authorized()) return;
    handleConfigReadback();
    return;
  }

  if (server.method() != HTTP_POST) {
    sendHeaders();
    server.send(405, "text/plain; charset=utf-8", "Metode harus POST");
    return;
  }
  if (!originAllowed()) {
    sendHeaders();
    server.send(403, "text/plain; charset=utf-8", "Origin ditolak");
    return;
  }
  int newDelay = delayS;
  int newOn = sensorOn;
  int newOff = sensorOff;
  int newMode = mode;
  if (server.hasArg("delay_s")) {
    if (!faParseStrictInt(server.arg("delay_s").c_str(), &newDelay) ||
        !faValidDelaySeconds(newDelay)) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "delay_s harus 5-200 detik");
      return;
    }
  }
  if (server.hasArg("sensor_on")) {
    if (!faParseStrictInt(server.arg("sensor_on").c_str(), &newOn)) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "Histeresis harus 10-20%");
      return;
    }
  }
  if (server.hasArg("sensor_off")) {
    if (!faParseStrictInt(server.arg("sensor_off").c_str(), &newOff)) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "Histeresis harus 10-20%");
      return;
    }
  }
  if (server.hasArg("sensor_on") || server.hasArg("sensor_off")) {
    if (!faValidThreshold(newOn, newOff)) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "Histeresis harus 10-20%");
      return;
    }
  }
  if (server.hasArg("mode")) {
    newMode = faParseMode(server.arg("mode").c_str());
    if (newMode < 0) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "Mode tidak dikenal");
      return;
    }
  }
  if (!authorized() || !actionAllowed()) return;

  delayS = newDelay;
  sensorOn = newOn;
  sensorOff = newOff;
  mode = newMode;
  if (!persistState()) {
    sendHeaders();
    server.send(503, "text/plain; charset=utf-8",
                "Konfigurasi aktif di memori; penyimpanan NVS gagal dan akan dicoba lagi");
    return;
  }
  handleConfigReadback();
}

static void handleOverride() {
  if (server.method() != HTTP_POST) {
    sendHeaders();
    server.send(405, "text/plain; charset=utf-8", "Metode harus POST");
    return;
  }
  if (!originAllowed()) {
    sendHeaders();
    server.send(403, "text/plain; charset=utf-8", "Origin ditolak");
    return;
  }
  const int newMode = faParseMode(server.arg("mode").c_str());
  if (newMode < 0) {
    sendHeaders();
    server.send(400, "text/plain; charset=utf-8", "Mode tidak dikenal");
    return;
  }
  if (!authorized() || !actionAllowed()) return;
  mode = newMode;
  if (!persistState()) {
    sendHeaders();
    server.send(503, "text/plain; charset=utf-8",
                "Mode aktif di memori; penyimpanan NVS gagal dan akan dicoba lagi");
    return;
  }
  // Return the FULL status document, not a partial {"mode":...} fragment, so
  // the dashboard can repaint from the response without stale/empty fields.
  handleStatus();
}

// Prepare a strong AP password before any radio/ADC init. A configured
// FLOODALERT_AP_PASS is honoured only when it passes faValidApPass(); otherwise
// a fresh 128-bit random passphrase is persisted in the existing Preferences
// namespace and shown only on the local Serial console for provisioning.
static void initApPass() {
#if defined(FLOODALERT_AP_PASS)
  if (faValidApPass(FLOODALERT_AP_PASS)) {
    snprintf(apPass, sizeof(apPass), "%s", FLOODALERT_AP_PASS);
    return;
  }
  Serial.println("FLOODALERT_AP_PASS lemah; memakai sandi acak per perangkat");
#endif
  const String stored = prefs.getString("ap_pass", "");
  if (faValidApPass(stored.c_str())) {
    snprintf(apPass, sizeof(apPass), "%s", stored.c_str());
    return;
  }
  uint8_t seed[16];
  faSecureRandom(seed, sizeof(seed));
  faBytesToHex(seed, sizeof(seed), apPass, sizeof(apPass));
  if (prefs.putString("ap_pass", apPass) != strlen(apPass)) {
    Serial.println("NVS: gagal menulis ap_pass; sandi hanya berlaku boot ini");
  }
}

static void startAccessPoint() {
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(apSsid, sizeof(apSsid), "FLOODALERT-%04X", (unsigned)(mac & 0xFFFFu));
  // TIDAK ada konstanta XOR-MAC publik: sandi AP bukan turunan MAC.
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid, apPass);
  netState = NET_AP;
  registerMdns();
  Serial.print("AP: "); Serial.print(apSsid);
  Serial.print(" sandi: "); Serial.println(apPass);
  Serial.println("URL: http://192.168.4.1 atau http://floodalert.local");
}

static int scanI2C() {
  int found = 0;
  Serial.println(F("Scan I2C:"));
  for (int addr = 1; addr < 127; ++addr) {
    Wire.beginTransmission((uint8_t)addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(F(" perangkat 0x"));
      Serial.println((int)addr, HEX);
      ++found;
    }
  }
  if (found == 0) Serial.println(F(" tidak ada perangkat"));
  return found;
}

#if !defined(FLOODALERT_MODE_4LEVEL)
// Sub-sampel dikumpulkan di loop() setiap ADC_SUBSAMPLE_MS; di sini
// pengambilan keputusan. Tidak ada lima analogRead() berturut-turut.
static void sampleSensor() {
  volts = faAdcToVoltsCalibrated(raw, FA_ADC_MIN_MV, FA_ADC_MAX_MV);

  const unsigned long now = millis();
  sensorStateMachine = faNextSensorState(sensorStateMachine, raw);
  sensorFault = sensorStateMachine == FA_SENSOR_FAULT;
  // Keputusan bahaya tetap dihitung dari ambang, termasuk saat bacaan berada di
  // tepi rentang: air tinggi yang jenuh boleh menyalakan buzzer. Yang ditekan
  // hanya indikasi AMAN saat gangguan, bukan keluaran peringatan.
  const bool nextWet = faWetDecision(raw, sensorOn, sensorOff, wet);
  wet = nextWet;
  alarmStateMachine =
      faNextAlarm(alarmStateMachine, wet, mode, (unsigned long)delayS, now);
  alarmOn = alarmStateMachine.state != FA_ALARM_IDLE;
  lastWetMs = alarmStateMachine.lastWetMs;
  if (sensorStateMachine != prevSensorStateMachine ||
      alarmStateMachine.state != prevAlarmStateMachine) {
    Serial.print("STATE sensor=");
    Serial.print(faSensorStateKey(sensorStateMachine));
    Serial.print(" alarm=");
    Serial.println(faAlarmStateKey(alarmStateMachine.state));
    prevSensorStateMachine = sensorStateMachine;
    prevAlarmStateMachine = alarmStateMachine.state;
  }
  const FaOutputs out = faOutputPolicy(wet, alarmOn, mode, sensorFault);
  redOn = out.red;
  greenOn = out.green;
  buzzerOn = out.buzzer;
  digitalWrite(PIN_LED_RED, redOn ? HIGH : LOW);
  digitalWrite(PIN_LED_GREEN, greenOn ? HIGH : LOW);
  digitalWrite(PIN_BUZZER, buzzerOn ? HIGH : LOW);
}
#endif  // !FLOODALERT_MODE_4LEVEL

#if defined(FLOODALERT_MODE_4LEVEL)
// Cari indeks GPIO34 di LEVEL_PINS agar strobo mengikuti pin tersebut otomatis
// saat peta level di-remap; pakai fallback bila 34 tidak ditemukan.
static int levelStrobeIndex() {
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    if (LEVEL_PINS[i] == 34) return i;
  }
  return LEVEL_STROBE_INDEX;
}

// Empat input digital dibaca, di-debounce, lalu histeresis level menahan flap.
// LED level digerakkan transistor papan (ESP32 tidak drive): GPIO26/27 tidak
// disentuh di mode ini. Latch delay-off ADC tidak dipakai.
static void sampleLevels() {
  if (!levelReady) {
    for (int i = 0; i < 4; ++i) {
      faDebInit(&levelDeb[i], false, LEVEL_DEBOUNCE_NEED);
    }
    faPulseInit(&levelPulse);
    faLevelHystInit(&levelHyst, FA_NORMAL);
    levelReady = true;
  }

  for (int i = 0; i < 4; ++i) {
    const bool act = faInputActive(digitalRead(LEVEL_PINS[i]) == HIGH, &levelCfg[i]);
    // Strobo berkedip sendiri: jendela pulsa, bukan debounce sampel berturut.
    if (i == levelStrobeIndex()) {
      levelActive[i] = faPulseUpdate(&levelPulse, act, millis(), FA_PULSE_WINDOW_MS);
    } else {
      levelActive[i] = faDebUpdate(&levelDeb[i], act);
    }
  }
  levelStatus = faLevelHystUpdate(&levelHyst, faStatusLevel(levelActive), 1, 2);
  levelWater = faHighestWetElectrode(levelActive);

  // Jembatan ke variabel global yang dipakai status, LCD dan MQTT.
  // Semua-aktif TIDAK dimasukkan ke sensorFault: air nyata mencapai L4
  // memang pola semua-aktif dan wajib terbaca BAHAYA tanpa fault.
  // faAllActiveFault tetap didokumentasikan untuk diskriminator mendatang
  // (sakelar papan OFF/sadapan mengambang vs L4 nyata) setelah ukur §7.
  sensorFault = faLevelFault(levelActive);
  wet = levelStatus != FA_NORMAL;
  alarmOn = (levelStatus == FA_BAHAYA) || mode == FA_MODE_TEST;
  redOn = false;
  greenOn = false;
  // GPIO25 tidak di-drive (buzzer hardware papan); buzzerOn tetap false,
  // sehingga field "buzzer" pada status jujur melaporkan keluaran ESP32.
}
#endif  // FLOODALERT_MODE_4LEVEL

// Mencatat satu sampel sensor ke ring buffer riwayat. Tidak ada pengukuran
// daya/energi: nilainya hanya tegangan dan status basah dari ADC.
static void sampleHistory() {
  hist[histHead].t_s = millis() / 1000UL;
  hist[histHead].raw = raw;
  hist[histHead].volts = volts;
  hist[histHead].wet = wet;
  histHead = (histHead + 1) % HIST_LEN;
  if (histCount < HIST_LEN) ++histCount;
}

// mqtt.h dipakai di sini, setelah semua global dan formatter status tersedia.
#include "mqtt.h"

// Bandingkan baris terpadu dengan cache; tulis hanya bila berubah agar LCD
// tidak berkedip dan bus I2C tidak dibanjiri data.
static bool lcdCommitRow(uint8_t row, const char *padded) {
  if (row >= LCD_ROWS) return false;
  if (lcdCacheValid && memcmp(lcdCache[row], padded, LCD_COLUMNS) == 0) return false;
  memcpy(lcdCache[row], padded, LCD_COLUMNS + 1);
  return true;
}

// Waktu animasi dapat dipercepat/dilewati lewat flag kompilasi tanpa mengubah
// mesin status murni: -DFLOODALERT_BOOT_FAST (8x) atau -DFLOODALERT_BOOT_SKIP.
// Alarm dan validasi sensor tetap diproses normal dalam kedua mode.
static unsigned long faLcdElapsedMs() {
#if defined(FLOODALERT_BOOT_SKIP)
  return 0xFFFFFFFFUL;
#elif defined(FLOODALERT_BOOT_FAST)
  return (millis() - lcdBootMs) * 8UL;
#else
  return millis() - lcdBootMs;
#endif
}

// Menyusun satu layar 20x4 sesuai state aktif. Semua baris selalu tepat 20
// karakter setelah faPadRow, jadi tidak ada sisa karakter dari layar lama.
static void refreshLcd() {
  if (!lcdOk || !lcd) return;
  char line[LCD_COLUMNS + 1];
  char text[LCD_COLUMNS + 1];
  char src[LCD_ROWS][LCD_COLUMNS + 1];

  const bool setupDone = (bootPhase == BOOT_READY);
  const unsigned long elapsed = faLcdElapsedMs();
  const unsigned long spinMs = millis() - lcdBootMs;
#if defined(FLOODALERT_MODE_4LEVEL)
  const bool samplesSeen = levelReady;
#else
  const bool samplesSeen = faSampleWindowReady(&adcWindow);
#endif
  lcdState = faLcdChooseState(alarmOn, sensorFault, samplesSeen, setupDone, elapsed);
  {
    static int prevLcdKey = -1;
    const int lcdKeyNow = (int)lcdState;
    if (lcdKeyNow != prevLcdKey) {
      Serial.print("STATE lcd=");
      Serial.println(faLcdStateKey(lcdState));
      prevLcdKey = lcdKeyNow;
    }
  }

  switch (lcdState) {
    case FA_LCD_SPLASH:  // SCREEN 1 - POWER ON
      snprintf(src[0], sizeof(src[0]), " ");
      snprintf(src[1], sizeof(src[1]), "     FLOODALERT");
      snprintf(src[2], sizeof(src[2]), "    SYSTEM START");
      snprintf(src[3], sizeof(src[3]), " ");
      break;
    case FA_LCD_LOGO:  // SCREEN 2 - ASCII LOGO (20x4 persis)
      for (uint8_t r = 0; r < LCD_ROWS; ++r) {
        snprintf(src[r], sizeof(src[r]), "%s", faLcdArtRow(FA_ART_WORDMARK, 0, r));
      }
      break;
    case FA_LCD_BOOT: {  // SCREEN 3 - INITIALIZATION
      // Empat tonggak nyata yang sudah selesai saat setup(); bukan persentase
      // buatan. Bila LCD tidak terdeteksi, jumlah '#' berkurang dengan jujur.
      unsigned int done = 0;
      if (netState != NET_CONNECTING) ++done;
      if (bootPhase >= BOOT_I2C) ++done;
      if (i2cDevices > 0) ++done;
      if (bootPhase == BOOT_READY) ++done;
      char bar[LCD_COLUMNS + 1];
      faLcdProgressBar(bar, sizeof(bar), done);
      snprintf(src[0], sizeof(src[0]), "FLOODALERT %s", FA_VERSION);
      snprintf(src[1], sizeof(src[1]), "%s", bar);
      snprintf(src[2], sizeof(src[2]), "INITIALIZING...");
      snprintf(src[3], sizeof(src[3]), "PLEASE WAIT %c", faLcdSpinnerChar(spinMs));
      break;
    }
    case FA_LCD_DIAGNOSTIC:  // SCREEN 4 - HARDWARE CHECK
      snprintf(src[0], sizeof(src[0]), "HARDWARE CHECK");
      snprintf(src[1], sizeof(src[1]), "ESP32       : OK");
      snprintf(src[2], sizeof(src[2]), "LCD 2004    : %s", lcdOk ? "OK" : "NO");
      snprintf(src[3], sizeof(src[3]), "SENSOR      : CHECK");
      break;
    case FA_LCD_SENSOR_INIT:
#if defined(FLOODALERT_MODE_4LEVEL)
      snprintf(src[0], sizeof(src[0]), "    SENSOR INIT");
      snprintf(src[1], sizeof(src[1]), "PEMBACAAN DIGITAL");
      snprintf(src[2], sizeof(src[2]), "GPIO32-35 INPUT");
      snprintf(src[3], sizeof(src[3]), "     WAITING...");
#else
      snprintf(src[0], sizeof(src[0]), "    SENSOR INIT");
      snprintf(src[1], sizeof(src[1]), "  MEDIAN-5 FILTER");
      snprintf(src[2], sizeof(src[2]), "SAMPLES:%d/5", adcWindow.count);
      snprintf(src[3], sizeof(src[3]), "     WAITING...");
#endif
      break;
    case FA_LCD_READY:  // SCREEN 5 - SYSTEM READY (hanya setelah validasi)
      snprintf(src[0], sizeof(src[0]), "FLOODALERT ONLINE");
      snprintf(src[1], sizeof(src[1]), "SYSTEM READY");
      // Token TIDAK pernah ditampilkan di LCD maupun dicetak ke Serial: kedua
      // kanal itu pasif dan dapat dilihat siapa pun di dekat perangkat.
      snprintf(src[2], sizeof(src[2]), "MONITORING WATER");
      snprintf(src[3], sizeof(src[3]), "STATUS: STANDBY");
      break;
    case FA_LCD_ALARM:
#if defined(FLOODALERT_MODE_4LEVEL)
    {
      char bar[7];  // faLevelBar butuh 6 karakter + NUL
      faLevelBar(bar, sizeof(bar), levelWater);
      snprintf(src[0], sizeof(src[0]), "!!! WATER ALERT !!!");
      snprintf(src[1], sizeof(src[1]), "STATUS: %s", faWaterLevelLabel(levelWater));
      snprintf(src[2], sizeof(src[2]), "%s TINGKAT %d", bar, levelWater);
      snprintf(src[3], sizeof(src[3]), "%s", sensorFault ? "FAULT: CEK ELEKTRODA" : "ALARM: ON");
    }
#else
      snprintf(src[0], sizeof(src[0]), "!!! WATER ALERT !!!");
      snprintf(src[1], sizeof(src[1]), "STATUS: AIR TINGGI!");
      snprintf(src[2], sizeof(src[2]), "ADC:%4d  V:%4.2f", raw, volts);
      snprintf(src[3], sizeof(src[3]), "ALARM: ON");
#endif
      break;
    case FA_LCD_SENSOR_FAULT:
#if defined(FLOODALERT_MODE_4LEVEL)
    {
      char bar[7];  // faLevelBar butuh 6 karakter + NUL
      faLevelBar(bar, sizeof(bar), levelWater);
      snprintf(src[0], sizeof(src[0]), "!! SENSOR FAULT !!");
      snprintf(src[1], sizeof(src[1]), "STATUS: %s", faWaterLevelLabel(levelWater));
      snprintf(src[2], sizeof(src[2]), "%s TINGKAT %d", bar, levelWater);
      snprintf(src[3], sizeof(src[3]), "CEK ELEKTRODA/GPIO");
    }
#else
      snprintf(src[0], sizeof(src[0]), "!! SENSOR FAULT !!");
      snprintf(src[1], sizeof(src[1]), "STATUS: SENSOR?");
      snprintf(src[2], sizeof(src[2]), "ADC: INVALID");
      snprintf(src[3], sizeof(src[3]), "CHECK SENSOR WIRE");
#endif
      break;
    case FA_LCD_MONITOR:
    default:
#if defined(FLOODALERT_MODE_4LEVEL)
    {
      char bar[7];  // faLevelBar butuh 6 karakter + NUL
      faLevelBar(bar, sizeof(bar), levelWater);
      char bits[5];
      for (int i = 0; i < 4; ++i) bits[i] = levelActive[i] ? '1' : '0';
      bits[4] = '\0';
      snprintf(src[0], sizeof(src[0]), "FLOODALERT SYSTEM");
      snprintf(src[1], sizeof(src[1]), "STATUS: %s", faWaterLevelLabel(levelWater));
      snprintf(src[2], sizeof(src[2]), "%s L:%s", bar, bits);
      snprintf(src[3], sizeof(src[3]), "MODE:%s", faModeKeyFor(mode));
    }
#else
      snprintf(src[0], sizeof(src[0]), "FLOODALERT SYSTEM");
      snprintf(src[1], sizeof(src[1]), "STATUS: AMAN");
      snprintf(text, sizeof(text), "ADC:%4d  V:%4.2f", raw, volts);
      snprintf(src[2], sizeof(src[2]), "%s", text);
      snprintf(src[3], sizeof(src[3]), "MODE:%s", faModeKeyFor(mode));
#endif
      break;
  }

  faPadRow(src[0], line, sizeof(line), LCD_COLUMNS);
  if (lcdCommitRow(0, line)) {
    lcd->setCursor(0, 0);
    lcd->print(line);
  }
  faPadRow(src[1], line, sizeof(line), LCD_COLUMNS);
  if (lcdCommitRow(1, line)) {
    lcd->setCursor(0, 1);
    lcd->print(line);
  }
  faPadRow(src[2], line, sizeof(line), LCD_COLUMNS);
  if (lcdCommitRow(2, line)) {
    lcd->setCursor(0, 2);
    lcd->print(line);
  }
  faPadRow(src[3], line, sizeof(line), LCD_COLUMNS);
  if (lcdCommitRow(3, line)) {
    lcd->setCursor(0, 3);
    lcd->print(line);
  }
  lcdCacheValid = true;
}

void setup() {
  Serial.begin(115200);
#if defined(FLOODALERT_MODE_4LEVEL)
  // VERIFIKASI: pull-up/pull-down eksternal dan COM sensor belum terukur; pin
  // dibaca sebagai INPUT murni, tegangan wajib <= 3,3 V sebelum disambung.
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    pinMode(LEVEL_PINS[i], INPUT);
  }
  // Buzzer milik hardware papan indikator: GPIO25 (dan GPIO26/27) tidak
  // dikonfigurasi ESP32 pada mode 4-level.
#else
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_BUZZER, LOW);
#endif

  const uint64_t mac = ESP.getEfuseMac();
  faMqttDeviceId(mac, nodeId, sizeof(nodeId));

  if (!prefs.begin("floodalert", false)) {
    Serial.println("NVS: gagal membuka namespace floodalert");
  }

  // Semua material rahasia diambil dari RNG perangkat denganEntropi dinyalakan
  // secara eksplisit, SEBELUM WiFi/ADC diinisialisasi. Token 128-bit = 32 hex.
  // Tidak ada turunan MAC dan tidak ada esp_random() % dua kali.
  // Token disimpan di NVS (plaintext), TIDAK dicetak ke Serial/LCD; operator
  // dapat mengetik token provisioning lewat konsol Serial lokal.
#if defined(FLOODALERT_TOKEN)
  if (!faValidConfiguredToken(FLOODALERT_TOKEN)) {
    Serial.println("FLOODALERT_TOKEN tidak valid; memakai token acak 128-bit");
    uint8_t tokenBytes[16];
    faSecureRandom(tokenBytes, sizeof(tokenBytes));
    faBytesToHex(tokenBytes, sizeof(tokenBytes), tokenValue, sizeof(tokenValue));
    if (prefs.putString("token", tokenValue) != strlen(tokenValue)) {
      Serial.println("NVS: gagal menulis token hasil generate");
    }
    tokenEnrolled = false;
  } else {
    snprintf(tokenValue, sizeof(tokenValue), "%s", FLOODALERT_TOKEN);
    tokenEnrolled = true;
  }
#else
  const String storedToken = prefs.getString("token", "");
  if (!faValidConfiguredToken(storedToken.c_str())) {
    uint8_t tokenBytes[16];
    faSecureRandom(tokenBytes, sizeof(tokenBytes));
    faBytesToHex(tokenBytes, sizeof(tokenBytes), tokenValue, sizeof(tokenValue));
    if (prefs.putString("token", tokenValue) != strlen(tokenValue)) {
      Serial.println("NVS: gagal menulis token hasil generate");
    }
    tokenEnrolled = false;
  } else {
    snprintf(tokenValue, sizeof(tokenValue), "%s", storedToken.c_str());
    tokenEnrolled = prefs.getBool("enrolled", false);
  }
#endif
  if (!tokenEnrolled) {
    Serial.println("Provisioning: ketik token dashboard 32-64 karakter di Serial monitor lalu Enter");
  }
  initApPass();

  // GPIO34 adalah ADC1 input-only. Atur resolusi 12-bit dan attenuasi 11 dB
  // secara eksplisit (rentang ~150-3100 mV sesuai kalibrasi di logic.h).
  // Ini konfigurasi perangkat, BUKAN klaim hardware terverifikasi.
#if !defined(FLOODALERT_MODE_4LEVEL)
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SENSOR, ADC_11db);
#endif

  sensorOn = prefs.getInt("sensor_on", SENSOR_ON_EXAMPLE);
  sensorOff = prefs.getInt("sensor_off", SENSOR_OFF_EXAMPLE);
  if (!faValidThreshold(sensorOn, sensorOff)) {
    sensorOn = SENSOR_ON_EXAMPLE;
    sensorOff = SENSOR_OFF_EXAMPLE;
  }
  delayS = prefs.getInt("delay_s", DELAY_DEFAULT_S);
  if (!faValidDelaySeconds(delayS)) delayS = DELAY_DEFAULT_S;
  const int savedMode = prefs.getInt("mode", FA_MODE_AUTO);
  mode = (savedMode >= 0 && savedMode < FA_MODE_COUNT) ? savedMode : FA_MODE_AUTO;

  // Bayang nilai tersimpan: persistState() hanya menulis kunci yang berubah.
  persistedOn = sensorOn;
  persistedOff = sensorOff;
  persistedDelay = delayS;
  persistedMode = mode;

  bootPhase = BOOT_WIFI;
  bootMs = millis();
  if (strlen(FLOODALERT_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(FLOODALERT_SSID, FLOODALERT_PASS);
    netState = NET_CONNECTING;
  } else {
    startAccessPoint();
  }

  bootPhase = BOOT_I2C;
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setTimeOut(100);
  i2cDevices = scanI2C();
  Wire.beginTransmission(LCD_ADDR_PRIMARY);
  if (Wire.endTransmission() == 0) {
    lcdAddr = LCD_ADDR_PRIMARY;
    lcdOk = true;
  } else {
    Wire.beginTransmission(LCD_ADDR_ALT);
    if (Wire.endTransmission() == 0) {
      lcdAddr = LCD_ADDR_ALT;
      lcdOk = true;
    }
  }
  if (lcdOk) {
    lcd = new LiquidCrystal_I2C(lcdAddr, LCD_COLUMNS, LCD_ROWS);
    lcd->init();
    lcd->backlight();
  } else {
    Serial.println("LCD I2C tidak terdeteksi (0x27/0x3F)");
  }

#if defined(FLOODALERT_ENABLE_MQTT) && defined(FLOODALERT_BROKER)
  mqttEnabled = faMqttConfigured(FLOODALERT_BROKER);
  mqttInit(nodeId);
#endif
  otaSetup();

  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.on("/api/config", handleConfig);
  server.on("/api/override", handleOverride);
  server.on("/api/history", handleHistory);
  server.on("/api/export", handleExport);
  server.on("/chart", handleChart);
  const char *collectHeaders[] = {"Cookie", "Origin", "Host"};
  server.collectHeaders(collectHeaders, 3);
  server.begin();
  bootPhase = BOOT_READY;
  // Animasi splash dihitung dari akhir setup agar terlihat penuh setelah
  // inisialisasi (WiFi/LCD) yang memang berjalan di setup().
  lcdBootMs = millis();
  lastSensorMs = millis();
  lastHistMs = lastSensorMs;
  lastLcdMs = lastSensorMs;
  lastSaveMs = lastSensorMs;
  persistMachine.lastSavedMs = lastSaveMs;
  Serial.println("FLOODALERT siap");
}

void loop() {
  const unsigned long now = millis();
  pollSerialProvisioning();
  server.handleClient();
  otaHandle();
  mqttLoop();

  if (netState == NET_CONNECTING) {
    const bool connected = WiFi.status() == WL_CONNECTED;
    const FaNetState nextNet =
        faNextNetState(FA_NET_CONNECTING, connected,
                       !connected && now - bootMs >= STA_TIMEOUT_MS);
    if (nextNet == FA_NET_STA) {
      netState = NET_STA;
      registerMdns();
      Serial.print("STATE net=");
      Serial.print(faNetStateKey(nextNet));
      Serial.print(" IP: "); Serial.println(WiFi.localIP());
    } else if (nextNet == FA_NET_AP) {
      Serial.print("STATE net=");
      Serial.println(faNetStateKey(nextNet));
      startAccessPoint();
    }
  }

#if defined(FLOODALERT_MODE_4LEVEL)
  if (now - lastLevelMs >= LEVEL_SAMPLE_MS) {
    lastLevelMs = now;
    sampleLevels();
  }
#else
  // Pembacaan ADC periodik; loop() tetap non-blok. Setiap subsample masuk ke
  // jendela tetap; `raw` hanya diperbarui saat jendela penuh agar median-5
  // tidak pernah memakai buffer yang belum lengkap.
  if (now - lastSubMs >= ADC_SUBSAMPLE_MS) {
    lastSubMs = now;
    faSampleWindowPush(&adcWindow, analogRead(PIN_SENSOR));
    if (faSampleWindowReady(&adcWindow)) {
      raw = faApplySensorPolarity(faSampleWindowMedian(&adcWindow),
                                  FLOODALERT_SENSOR_INVERT);
    }
  }

  if (now - lastSensorMs >= SENSOR_SAMPLE_MS) {
    lastSensorMs = now;
    sampleSensor();
  }
#endif
  if (now - lastHistMs >= HIST_SAMPLE_MS) {
    lastHistMs = now;
    sampleHistory();
  }
  const bool animating = (lcdState == FA_LCD_SPLASH || lcdState == FA_LCD_LOGO ||
                          lcdState == FA_LCD_BOOT);
  if (now - lastLcdMs >= (animating ? LCD_ANIM_MS : LCD_REFRESH_MS)) {
    lastLcdMs = now;
    refreshLcd();
  }
  if (now - lastSaveMs >= SAVE_MS) {
    const FaPersistState prevPersistState = persistMachine.state;
    persistMachine = faNextPersist(persistMachine, sensorOn != persistedOn,
                                   sensorOff != persistedOff,
                                   delayS != persistedDelay,
                                   mode != persistedMode, now, SAVE_MS);
    lastSaveMs = now;
    if (persistMachine.state != prevPersistState) {
      Serial.print("STATE persist=");
      Serial.println(faPersistStateKey(persistMachine.state));
    }
    if (persistMachine.state == FA_PERSIST_SAVING) {
      persistState();
    }
  }
}
