// FLOODALERT - alat peraga peringatan ketinggian air (ESP32 DevKit).
// Satu tingkat peringatan: basah/kering. Ambang contoh HARUS dikalibrasi.
//
// Peta pin: GPIO34 = sensor air (ADC1, input-only, maks 3,3 V),
// GPIO26 = LED merah via 220 ohm, GPIO27 = LED hijau via 220 ohm,
// GPIO25 = buzzer (polaritas aktif harus diverifikasi), GPIO21/22 = I2C LCD.
// Gunakan satu sumber 5 V teratur; USB, 5 V dan 3V3 tidak boleh bersamaan.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include "logic.h"
#include "web_ui.h"

// secrets.h harus lebih dulu: guard OTA/MQTT di bawah membaca define darinya.
#if __has_include("secrets.h")
#include "secrets.h"
#endif

#if defined(FLOODALERT_OTA_PASS)
#include <ArduinoOTA.h>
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

static const int PIN_SENSOR = 34;
static const int PIN_LED_RED = 26;
static const int PIN_LED_GREEN = 27;
static const int PIN_BUZZER = 25;
static const int PIN_SDA = 21;
static const int PIN_SCL = 22;

static const uint8_t LCD_ADDR_PRIMARY = 0x27;
static const uint8_t LCD_ADDR_ALT = 0x3F;
static const int LCD_COLUMNS = 20;
static const int LCD_ROWS = 4;

static const unsigned long SENSOR_SAMPLE_MS = 500UL;
// Sub-sampel ADC diambil setiap 5 ms, bukan berturut-turut dalam mikrodetik.
// Tanpa delay() di loop().
static const unsigned long ADC_SUBSAMPLE_MS = 5UL;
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
static const size_t STATUS_BUF = 1200;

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
static char apSsid[32] = {0};
static char apPass[16] = {0};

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

// Throttle percobaan autentikasi (terpisah dari action gate).
static unsigned int authFailures = 0;
static unsigned long authBlockedUntilMs = 0;
static bool tokenEnrolled = false;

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
    Serial.println("OTA tidak aktif: sandi lemah (min 12 karakter, 3 kelas)");
    return;
  }
  if (strcmp(FLOODALERT_OTA_PASS, tokenValue) == 0) {
    Serial.println("OTA tidak aktif: sandi sama dengan token dashboard");
    return;
  }
  ArduinoOTA.setPort(8266);  // bawaan core adalah 3232; kontrak memakai 8266
  ArduinoOTA.setHostname("floodalert");
  ArduinoOTA.setPassword(FLOODALERT_OTA_PASS);
  ArduinoOTA.onStart(otaOnStart);
  ArduinoOTA.onEnd(otaOnEnd);
  ArduinoOTA.onError([](ota_error_t) { otaErrorEvent = true; });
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
                    "script-src 'unsafe-inline'; connect-src 'self'");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Cache-Control", "no-store");
}

static bool authAllowedNow() {
  static FaAuthState prevAuthState = FA_AUTH_OPEN;
  const FaAuthState nextAuth =
      faNextAuthState(authBlockedUntilMs ? FA_AUTH_BLOCKED : FA_AUTH_OPEN,
                      false, millis(), authBlockedUntilMs);
  if (nextAuth != prevAuthState) {
    Serial.print("STATE auth=");
    Serial.println(faAuthStateKey(nextAuth));
    prevAuthState = nextAuth;
  }
  return nextAuth == FA_AUTH_OPEN;
}

static void authNoteFailure() {
  if (authFailures < 1000u) ++authFailures;
  const unsigned long backoff = faAuthBackoffMs((int)authFailures);
  authBlockedUntilMs = (backoff == 0) ? 0 : (millis() + backoff);
}

static void authNoteSuccess() {
  authFailures = 0;
  authBlockedUntilMs = 0;
}

static void sendAuthThrottled() {
  unsigned long waitS = 1;
  const long remaining = (long)(authBlockedUntilMs - millis());
  if (remaining > 0) waitS = ((unsigned long)remaining + 999UL) / 1000UL;
  char retry[12];
  snprintf(retry, sizeof(retry), "%lu", waitS);
  server.sendHeader("Retry-After", retry);
  sendHeaders();
  server.send(429, "text/plain; charset=utf-8", "Terlalu banyak percobaan");
}

static bool authorized() {
  if (!authAllowedNow()) {
    sendAuthThrottled();
    return false;
  }
  char cookie[65];
  if (!faFindCookieValue(server.header("Cookie").c_str(), COOKIE_NAME,
                         cookie, sizeof(cookie)) ||
      !faValidCookieValue(cookie, sizeof(cookie) - 1) ||
      !faTokenEquals(cookie, tokenValue)) {
    authNoteFailure();
    sendHeaders();
    server.send(401, "text/plain; charset=utf-8", "Token tidak valid");
    return false;
  }
  authNoteSuccess();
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

static void persistState() {
  if (sensorOn != persistedOn) {
    prefs.putInt("sensor_on", sensorOn);
    persistedOn = sensorOn;
  }
  if (sensorOff != persistedOff) {
    prefs.putInt("sensor_off", sensorOff);
    persistedOff = sensorOff;
  }
  if (delayS != persistedDelay) {
    prefs.putInt("delay_s", delayS);
    persistedDelay = delayS;
  }
  if (mode != persistedMode) {
    prefs.putInt("mode", mode);
    persistedMode = mode;
  }
}

static bool originAllowed() {
  if (!server.hasHeader("Origin")) return true;
  return faOriginAllowed(server.header("Origin").c_str(), server.header("Host").c_str());
}

static void handleRoot() {
  // Enrolmen hanya lewat POST: token dikirim di badan request, bukan di URL,
  // sehingga tidak tertinggal di riwayat peramban maupun Referer.
  if (server.method() == HTTP_POST && server.hasArg("t")) {
    // Pertahanan tambahan: bila browser mengirim Origin, harus cocok dengan Host.
    // curl tidak mengirim Origin, jadi enrolmen lewat baris perintah tetap jalan.
    if (!originAllowed()) {
      sendHeaders();
      server.send(403, "text/plain; charset=utf-8", "Origin ditolak");
      return;
    }
    if (!authAllowedNow()) {
      sendAuthThrottled();
      return;
    }
    const String presented = server.arg("t");
    if (faValidCookieValue(presented.c_str(), 64) &&
        faTokenEquals(presented.c_str(), tokenValue)) {
      authNoteSuccess();
      prefs.putBool("enrolled", true);
      tokenEnrolled = true;
      char header[128];
      snprintf(header, sizeof(header),
               "%s=%s; HttpOnly; SameSite=Strict; Path=/",
               COOKIE_NAME, presented.c_str());
      server.sendHeader("Set-Cookie", header);
      server.sendHeader("Location", "/");
      sendHeaders();
      server.send(302, "text/plain; charset=utf-8", "Token tersimpan");
      return;
    }
    authNoteFailure();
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
  const int n = snprintf(buf, size,
      "{\"sensor_raw\":%d,\"sensor_v\":%.3f,\"wet\":%s,\"alarm\":%s,"
      "\"sensor_fault\":%s,\"led\":%s,\"buzzer\":%s,"
      "\"sensor_on\":%d,\"sensor_off\":%d,"
      "\"lcd\":%s,\"lcd_addr\":\"0x%02X\",\"uptime_s\":%lu,"
      "\"mode\":\"%s\",\"delay_s\":%d,"
      "\"boot_phase\":\"%s\",\"i2c_devices\":%d,\"wifi_state\":\"%s\","
      "\"ota_enabled\":%s,\"mqtt_enabled\":%s,"
      "\"hist_len\":%d%s}",
      raw, volts, onOff(wet), onOff(alarmOn), onOff(sensorFault),
      onOff(redOn), onOff(buzzerOn), sensorOn, sensorOff,
      onOff(lcdOk), lcdAddr, millis() / 1000UL,
      faModeKeyFor(mode), delayS, bootKey(), i2cDevices, netKey(),
      onOff(otaEnabled), onOff(mqttEnabled), histCount, aliasTail);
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
    newDelay = server.arg("delay_s").toInt();
    if (!faValidDelaySeconds(newDelay)) {
      sendHeaders();
      server.send(400, "text/plain; charset=utf-8", "delay_s harus 5-200 detik");
      return;
    }
  }
  if (server.hasArg("sensor_on")) newOn = server.arg("sensor_on").toInt();
  if (server.hasArg("sensor_off")) newOff = server.arg("sensor_off").toInt();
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
  persistState();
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
  persistState();
  char body[48];
  snprintf(body, sizeof(body), "{\"mode\":\"%s\"}", faModeKeyFor(mode));
  sendHeaders();
  server.send(200, "application/json", body);
}

static void startAccessPoint() {
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(apSsid, sizeof(apSsid), "FLOODALERT-%04X", (unsigned)(mac & 0xFFFFu));
  faFormatMacToken(mac ^ 0x123456789ABCULL, apPass, sizeof(apPass));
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
  lcdState = faLcdChooseState(alarmOn, sensorFault, faSampleWindowReady(&adcWindow), setupDone, elapsed);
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
      snprintf(src[0], sizeof(src[0]), "    SENSOR INIT");
      snprintf(src[1], sizeof(src[1]), "  MEDIAN-5 FILTER");
      snprintf(src[2], sizeof(src[2]), "SAMPLES:%d/5", adcWindow.count);
      snprintf(src[3], sizeof(src[3]), "     WAITING...");
      break;
    case FA_LCD_READY:  // SCREEN 5 - SYSTEM READY (hanya setelah validasi)
      snprintf(src[0], sizeof(src[0]), "FLOODALERT ONLINE");
      snprintf(src[1], sizeof(src[1]), "SYSTEM READY");
      if (!tokenEnrolled) {
        snprintf(src[2], sizeof(src[2]), "TOKEN (CATAT):");
        snprintf(src[3], sizeof(src[3]), "%.16s", tokenValue);
      } else {
        snprintf(src[2], sizeof(src[2]), "MONITORING WATER");
        snprintf(src[3], sizeof(src[3]), "STATUS: STANDBY");
      }
      break;
    case FA_LCD_ALARM:
      snprintf(src[0], sizeof(src[0]), "!!! WATER ALERT !!!");
      snprintf(src[1], sizeof(src[1]), "STATUS: AIR TINGGI!");
      snprintf(src[2], sizeof(src[2]), "ADC:%4d  V:%4.2f", raw, volts);
      snprintf(src[3], sizeof(src[3]), "ALARM: ON");
      break;
    case FA_LCD_SENSOR_FAULT:
      snprintf(src[0], sizeof(src[0]), "!! SENSOR FAULT !!");
      snprintf(src[1], sizeof(src[1]), "STATUS: SENSOR?");
      snprintf(src[2], sizeof(src[2]), "ADC: INVALID");
      snprintf(src[3], sizeof(src[3]), "CHECK SENSOR WIRE");
      break;
    case FA_LCD_MONITOR:
    default:
      snprintf(src[0], sizeof(src[0]), "FLOODALERT SYSTEM");
      snprintf(src[1], sizeof(src[1]), "STATUS: AMAN");
      snprintf(text, sizeof(text), "ADC:%4d  V:%4.2f", raw, volts);
      snprintf(src[2], sizeof(src[2]), "%s", text);
      snprintf(src[3], sizeof(src[3]), "MODE:%s", faModeKeyFor(mode));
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
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  const uint64_t mac = ESP.getEfuseMac();
  faMqttDeviceId(mac, nodeId, sizeof(nodeId));

  prefs.begin("floodalert", false);

  // Token acak per perangkat, bukan turunan MAC. Disimpan di NVS dan
  // ditampilkan di LCD sampai enrolmen pertama; tidak pernah dicetak ke Serial.
#if defined(FLOODALERT_TOKEN)
  snprintf(tokenValue, sizeof(tokenValue), "%s", FLOODALERT_TOKEN);
  tokenEnrolled = true;
#else
  const String storedToken = prefs.getString("token", "");
  if (storedToken.length() < 16) {
    const uint64_t r = ((uint64_t)esp_random() << 32) | (uint64_t)esp_random();
    snprintf(tokenValue, sizeof(tokenValue), "%016llx", (unsigned long long)r);
    prefs.putString("token", tokenValue);
    tokenEnrolled = false;
  } else {
    snprintf(tokenValue, sizeof(tokenValue), "%s", storedToken.c_str());
    tokenEnrolled = prefs.getBool("enrolled", false);
  }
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
