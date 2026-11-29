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
#include <Adafruit_INA219.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include "logic.h"

#if defined(FLOODALERT_OTA_PASS)
#include <ArduinoOTA.h>
static const size_t OTA_PASS_LEN = sizeof(FLOODALERT_OTA_PASS) - 1u;
#endif

#if !defined(FLOODALERT_ENABLE_MQTT)
static inline void mqttLoop() {}
#endif

#if __has_include("secrets.h")
#include "secrets.h"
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
static const uint8_t INA_ADDR = 0x40;
static const int LCD_COLUMNS = 20;
static const int LCD_ROWS = 4;

static const unsigned long SENSOR_SAMPLE_MS = 500UL;
// Sub-sampel ADC diambil setiap 5 ms, bukan berturut-turut dalam mikrodetik,
// sehingga jendela median 5 sampel membentang ~25 ms. Tanpa delay() di loop().
static const unsigned long ADC_SUBSAMPLE_MS = 5UL;
static const unsigned long POWER_SAMPLE_MS = 1000UL;
static const unsigned long LCD_REFRESH_MS = 1000UL;
static const unsigned long SAVE_MS = 60000UL;
static const unsigned long STA_TIMEOUT_MS = 20000UL;
static const unsigned long ACTION_GATE_MS = 300UL;
static const int HIST_LEN = 60;

// Contoh nilai, BUKAN hasil pengukuran. Kalibrasi dan simpan ke NVS.
static const int SENSOR_ON_EXAMPLE = 1600;
static const int SENSOR_OFF_EXAMPLE = 1360;  // selisih 15% dari SENSOR_ON
static const int DELAY_DEFAULT_S = 30;

static const char COOKIE_NAME[] = "floodalert_auth";
static const size_t STATUS_BUF = 1200;

// Hash halaman pertama: CI mengukur raw literal pertama sebagai INDEX_HTML.
// Semua baris `function` di JS sengaja diindentasi satu spasi supaya ino2cpp
// PlatformIO tidak mengira itu prototipe C++.
static const char INDEX_HTML[] PROGMEM = R"slx(<!doctype html>
<html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>FLOODALERT</title>
<style>
:root{color-scheme:dark;background:#0c1015;color:#e8edf2;font:15px system-ui,sans-serif}
body{max-width:560px;margin:40px auto;padding:0 18px}
h1{font-size:20px;margin:0 0 4px}
p.sub{color:#93a1af;margin:0 0 24px;font-size:13px}
.card{background:#161d25;border:1px solid #26313d;border-radius:14px;padding:20px}
.state{font-size:30px;font-weight:650;letter-spacing:-.5px}
.state.on{color:#ff6b6b}.state.off{color:#63d297}.state.fault{color:#ffc857}
.row{display:flex;justify-content:space-between;border-top:1px solid #26313d;padding:9px 0;font-size:13px}
.row span:last-child{color:#9fb0c0}
nav{display:flex;gap:8px;margin-top:18px}
button{flex:1;background:#1d2833;color:#dce6ef;border:1px solid #2d3b49;border-radius:9px;padding:11px;cursor:pointer;font:inherit}
button[aria-pressed=true]{background:#2d6cdf;border-color:#2d6cdf;color:#fff}
footer{color:#71808f;font-size:12px;margin-top:18px}
</style></head><body>
<h1>FLOODALERT</h1><p class="sub">Peringatan ketinggian air &middot; satu tingkat</p>
<div class="card">
<div id="state" class="state off">Memuat&hellip;</div>
<div class="row"><span>Sensor</span><span id="raw">-</span></div>
<div class="row"><span>Tegangan</span><span id="volts">-</span></div>
<div class="row"><span>LED / buzzer</span><span id="out">-</span></div>
<div class="row"><span>Daya / energi</span><span id="energy">-</span></div>
<div class="row"><span>LCD / INA219</span><span id="devices">-</span></div>
<div class="row"><span>Mode</span><span id="mode">-</span></div>
<nav>
<button id="m-auto" onclick="act('auto')">Otomatis</button>
<button id="m-silent" onclick="act('silent')">Senyap</button>
<button id="m-test" onclick="act('test')">Uji</button>
</nav></div>
<footer>Data diukur dari INA219 bila terpasang. Enroll: kirim POST ke / dengan field t=&lt;token&gt;</footer>
<script>
 const $ = (id) => document.getElementById(id);
 function paint(s) {
  const on = !!s.alarm;
  const fault = !!s.sensor_fault;
  $('state').textContent = on ? 'AIR TINGGI!' : (fault ? 'SENSOR?' : 'AMAN');
  $('state').className = 'state ' + (fault ? 'fault' : (on ? 'on' : 'off'));
  $('raw').textContent = s.sensor_raw + ' / ' + s.sensor_on + '-' + s.sensor_off;
  $('volts').textContent = Number(s.sensor_v).toFixed(2) + ' V';
  $('out').textContent = (s.led ? 'merah' : 'hijau') + ' / ' + (s.buzzer ? 'bunyi' : 'senyap');
  $('energy').textContent = (s.p_mw < 0 ? 'N/A' : s.p_mw.toFixed(0) + ' mW') + ' / ' + s.e_wh.toFixed(4) + ' Wh';
  $('devices').textContent = (s.lcd ? 'ada' : 'tidak ada') + ' / ' + s.i2c_devices + ' perangkat';
  $('mode').textContent = s.mode;
  for (const m of ['auto','silent','test']) $('m-' + m).setAttribute('aria-pressed', String(s.mode === m));
 }
 function act(mode, retried) {
  fetch('/api/override', {method: 'POST', headers: {'Content-Type': 'application/x-www-form-urlencoded'}, body: 'mode=' + encodeURIComponent(mode)}).then((r) => {
   if (r.status === 429 && !retried) setTimeout(() => act(mode, true), 350);
   return r.json();
  }).then((j) => { if (j && j.mode) paint(j); }).catch(() => {});
 }
 function poll() { fetch('/api/status').then((r) => r.json()).then(paint).catch(() => {}); }
 poll(); setInterval(poll, 1000);
</script></body></html>)slx";

// Halaman riwayat sengaja ditempatkan SETELAH INDEX_HTML: CI mengukur raw
// literal pertama sebagai dashboard. Tidak ada CDN; semua data dari perangkat.
static const char CHART_HTML[] PROGMEM = R"slx(<!doctype html>
<html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Riwayat FLOODALERT</title>
<style>
:root{color-scheme:dark;background:#0c1015;color:#e8edf2;font:14px system-ui,sans-serif}
body{max-width:620px;margin:36px auto;padding:0 18px}
h1{font-size:20px;margin:0 0 4px}
p.sub{color:#93a1af;margin:0 0 18px;font-size:12px}
.card{background:#161d25;border:1px solid #26313d;border-radius:12px;padding:16px;margin-bottom:14px}
.row{display:flex;justify-content:space-between;padding:6px 0;font-size:13px}
.row span:last-child{color:#9fb0c0}
.bar{height:9px;background:#1d2833;border-radius:9px;overflow:hidden;margin:6px 0 12px}
.bar i{display:block;height:100%;background:#2d6cdf;border-radius:9px}
.hot{background:#ff6b6b}
.fault{color:#ffc857}
table{width:100%;border-collapse:collapse;font-size:12px}
th,td{text-align:left;padding:5px 4px;border-bottom:1px solid #26313d}
th{color:#93a1af;font-weight:500}
a{color:#7aa7ff;font-size:12px}
</style></head><body>
<h1>Riwayat &amp; daya</h1>
<p class="sub">Daya diukur dari INA219 bila terpasang; bila tidak ada, nol ditampilkan apa adanya.</p>
<div class="card">
<div class="row"><span>Kadar sensor</span><span id="raw">-</span></div>
<div class="bar"><i id="rawbar"></i></div>
<div class="row"><span>Kondisi</span><span id="state">-</span></div>
<div class="row"><span>Daya</span><span id="power">-</span></div>
<div class="row"><span>Energi</span><span id="energy">-</span></div>
<div class="row"><span>Mode</span><span id="mode">-</span></div>
</div>
<div class="card"><table><thead><tr><th>Waktu (s)</th><th>Daya (mW)</th><th>Air</th></tr></thead>
<tbody id="rows"><tr><td colspan="3">Memuat&hellip;</td></tr></tbody></table></div>
<a href="/">Kembali ke dashboard</a>
<script>
 const $ = (id) => document.getElementById(id);
 function row(t, mw, wet) {
  const tr = document.createElement('tr');
  for (const v of [t, mw < 0 ? 'N/A' : mw.toFixed(0), wet ? 'tinggi' : 'normal']) {
   const td = document.createElement('td');
   td.textContent = v;
   tr.appendChild(td);
  }
  return tr;
 }
 function draw(s, h) {
  $('raw').textContent = s.sensor_raw + ' / ' + s.sensor_on + '-' + s.sensor_off;
  const pct = Math.max(0, Math.min(100, 100 * s.sensor_raw / Math.max(1, s.sensor_on)));
  $('rawbar').style.width = pct + '%';
  const fault = !!s.sensor_fault;
  $('rawbar').className = fault ? 'fault' : (s.alarm ? 'hot' : '');
  $('state').className = fault ? 'fault' : '';
  $('state').textContent = s.alarm ? 'AIR TINGGI!' : (fault ? 'SENSOR?' : 'AMAN');
  $('power').textContent = s.p_mw < 0 ? 'N/A' : s.p_mw.toFixed(0) + ' mW';
  $('energy').textContent = s.e_wh.toFixed(4) + ' Wh';
  $('mode').textContent = s.mode;
  const body = $('rows');
  body.textContent = '';
  if (!h.length) { body.appendChild(row('-', 0, false)); return; }
  for (const x of h) body.appendChild(row(x.t, x.mw, x.wet));
 }
 function load() {
  Promise.all([fetch('/api/status').then((r) => r.json()),
               fetch('/api/history').then((r) => r.json())])
   .then((v) => draw(v[0], v[1])).catch(() => {});
 }
 load(); setInterval(load, 2000);
</script></body></html>)slx";

enum NetState { NET_CONNECTING, NET_STA, NET_AP };
enum BootPhase { BOOT_WIFI, BOOT_I2C, BOOT_READY };

struct HistSample {
  unsigned long t_s;
  float mw;
  bool wet;
};

static WebServer server(80);
static Preferences prefs;
static Adafruit_INA219 ina(INA_ADDR);
static LiquidCrystal_I2C *lcd = nullptr;

static NetState netState = NET_CONNECTING;
static BootPhase bootPhase = BOOT_WIFI;
static unsigned long netDeadlineMs = 0;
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
static bool wet = false;
static bool alarmOn = false;
static bool redOn = false;
static bool greenOn = false;
static bool buzzerOn = false;
static unsigned long lastWetMs = 0;

static bool lcdOk = false;
static bool lcdFound = false;
static uint8_t lcdAddr = LCD_ADDR_PRIMARY;
static bool inaOk = false;
static float busV = 0.0f;
static float milliAmp = 0.0f;
static float milliWatt = 0.0f;
static double energyWh = 0.0;
static int i2cDevices = 0;
static bool otaEnabled = false;
static bool mqttEnabled = false;

static int adcWindow[5] = {0, 0, 0, 0, 0};
static int adcIndex = 0;
static int adcCount = 0;
static HistSample hist[HIST_LEN];
static int histHead = 0;
static int histCount = 0;

// Bayangan nilai NVS: tulis hanya jika benar-benar berubah (pakai dirty check).
static uint32_t persistedEWh = 0;
static int persistedOn = SENSOR_ON_EXAMPLE;
static int persistedOff = SENSOR_OFF_EXAMPLE;
static int persistedDelay = DELAY_DEFAULT_S;
static int persistedMode = FA_MODE_AUTO;

static unsigned long lastSubMs = 0;
static unsigned long lastSensorMs = 0;
static unsigned long lastPowerMs = 0;
static unsigned long lastLcdMs = 0;
static unsigned long lastSaveMs = 0;
static unsigned long lastActionMs = 0;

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

static void otaSetup() {
#if defined(FLOODALERT_OTA_PASS)
  if (OTA_PASS_LEN < 8u) {
    Serial.println("OTA tidak aktif: sandi kurang dari 8 karakter");
    return;
  }
  ArduinoOTA.setPort(8266);  // bawaan core adalah 3232; kontrak memakai 8266
  ArduinoOTA.setHostname("floodalert");
  ArduinoOTA.setPassword(FLOODALERT_OTA_PASS);
  ArduinoOTA.begin();
  otaEnabled = true;
  Serial.println("OTA aktif: floodalert.local:8266");
#else
  Serial.println("OTA tidak dikompilasi (FLOODALERT_OTA_PASS tidak didefinisikan)");
#endif
}

static void otaHandle() {
#if defined(FLOODALERT_OTA_PASS)
  if (otaEnabled) ArduinoOTA.handle();
#endif
}

// Alarm menyala saat basah (atau mode uji), bertahan delayS setelah kering.
// Mode senyap mematikan buzzer tetapi LED merah dan LCD tetap menunjukkan alarm.
static void faBuzzerLevel(bool isWet, bool isAlarm, int faMode,
                          bool &red, bool &green, bool &buzzer) {
  (void)isWet;
  red = isAlarm;
  green = !isAlarm;
  buzzer = isAlarm && faMode != FA_MODE_SILENT;
}

static void sendHeaders() {
  server.sendHeader("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; "
                    "script-src 'unsafe-inline'; connect-src 'self'");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Cache-Control", "no-store");
}

static bool authorized() {
  char cookie[65];
  if (!faFindCookieValue(server.header("Cookie").c_str(), COOKIE_NAME,
                         cookie, sizeof(cookie)) ||
      !faValidCookieValue(cookie, sizeof(cookie) - 1) ||
      !faTokenEquals(cookie, tokenValue)) {
    sendHeaders();
    server.send(401, "text/plain; charset=utf-8", "Token tidak valid");
    return false;
  }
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
  const uint32_t ewh = (uint32_t)(energyWh * 1000.0);
  if (ewh != persistedEWh) {
    prefs.putUInt("e_wh", ewh);
    persistedEWh = ewh;
  }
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
    const String presented = server.arg("t");
    if (faValidCookieValue(presented.c_str(), 64) &&
        faTokenEquals(presented.c_str(), tokenValue)) {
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
  }
  sendHeaders();
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

// 23 kunci FLOODALERT: 22 kunci kontrak ditambah penanda fault sensor.
static void buildStatusJson(char *buf, size_t size) {
  snprintf(buf, size,
      "{\"sensor_raw\":%d,\"sensor_v\":%.3f,\"wet\":%s,\"alarm\":%s,"
      "\"sensor_fault\":%s,\"led\":%s,\"buzzer\":%s,"
      "\"sensor_on\":%d,\"sensor_off\":%d,"
      "\"lcd\":%s,\"lcd_addr\":\"0x%02X\",\"uptime_s\":%lu,"
      "\"e_wh\":%.6f,\"p_mw\":%.1f,\"mode\":\"%s\",\"delay_s\":%d,"
      "\"boot_phase\":\"%s\",\"i2c_devices\":%d,\"wifi_state\":\"%s\","
      "\"token_required\":%s,\"ota_enabled\":%s,\"mqtt_enabled\":%s,"
      "\"hist_len\":%d}",
      raw, volts, onOff(wet), onOff(alarmOn), onOff(sensorFault),
      onOff(redOn), onOff(buzzerOn), sensorOn, sensorOff,
      onOff(lcdOk), lcdAddr,
      millis() / 1000UL, energyWh, inaOk ? milliWatt : -1.0, faModeKeyFor(mode), delayS,
      bootKey(), i2cDevices, netKey(), "true", onOff(otaEnabled),
      onOff(mqttEnabled), histCount);
}

// MQTT memakai 23 kunci yang sama plus empat alias untuk entitas discovery.
// sensor_fault sudah termasuk di 23 kunci dasar, jadi tidak diulang di sini.
// HTTP /api/status tetap 23 kunci persis seperti kontrak.
#if defined(FLOODALERT_ENABLE_MQTT)
static void buildMqttStatusJson(char *buf, size_t size) {
  buildStatusJson(buf, size);
  const size_t len = strlen(buf);
  if (len == 0 || len >= size || buf[len - 1] != '}') return;
  snprintf(buf + len - 1, size - len + 1,
           ",\"led_red\":%s,\"led_green\":%s,\"power_mw\":%.1f,"
           "\"energy_wh\":%.6f}",
           onOff(redOn), onOff(greenOn), inaOk ? milliWatt : -1.0, energyWh);
}
#endif  // FLOODALERT_ENABLE_MQTT

static void handleStatus() {
  static char body[STATUS_BUF];
  buildStatusJson(body, sizeof(body));
  sendHeaders();
  server.send(200, "application/json", body);
}

static void handleHistory() {
  static char body[4096];
  size_t pos = faAppendf(body, sizeof(body), 0, "[");
  for (int i = 0; i < histCount; ++i) {
    const int idx = (histCount < HIST_LEN) ? i : (histHead + i) % HIST_LEN;
    char row[96];
    const int n = snprintf(row, sizeof(row), "%s{\"t\":%lu,\"mw\":%.1f,\"wet\":%s}",
                           i ? "," : "", hist[idx].t_s, hist[idx].mw,
                           onOff(hist[idx].wet));
    if (n <= 0 || (size_t)n >= sizeof(row)) break;
    const size_t next = faAppendf(body, sizeof(body), pos, "%s", row);
    if (next == 0) break;
    pos = next;
  }
  if (pos != 0) faAppendf(body, sizeof(body), pos, "]");
  sendHeaders();
  server.send(200, "application/json", body);
}

static void handleExport() {
  static char body[4096];
  size_t pos = faAppendf(body, sizeof(body), 0, "t_s,mw,wet\n");
  for (int i = 0; i < histCount; ++i) {
    const int idx = (histCount < HIST_LEN) ? i : (histHead + i) % HIST_LEN;
    char row[80];
    const int n = (hist[idx].mw < 0)
                      ? snprintf(row, sizeof(row), "%lu,NA,%s\n",
                                 hist[idx].t_s, onOff(hist[idx].wet))
                      : snprintf(row, sizeof(row), "%lu,%.1f,%s\n",
                                 hist[idx].t_s, hist[idx].mw, onOff(hist[idx].wet));
    if (n <= 0 || (size_t)n >= sizeof(row)) break;
    const size_t next = faAppendf(body, sizeof(body), pos, "%s", row);
    if (next == 0) break;
    pos = next;
  }
  sendHeaders();
  server.send(200, "text/csv; charset=utf-8", body);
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

// Sub-sampel dikumpulkan di loop() setiap ADC_SUBSAMPLE_MS; di sini hanya
// median dan pengambilan keputusan. Tidak ada lima analogRead() berturut-turut.
static void sampleSensor() {
  raw = faMedian5(adcWindow, adcCount);
  volts = faAdcToVoltsCalibrated(raw, FA_ADC_MIN_MV, FA_ADC_MAX_MV);

  const unsigned long now = millis();
  sensorFault = !faSensorValid(raw);
  // Keputusan bahaya tetap dihitung dari ambang, termasuk saat bacaan berada di
  // tepi rentang: air tinggi yang jenuh boleh menyalakan buzzer. Yang ditekan
  // hanya indikasi AMAN saat gangguan, bukan keluaran peringatan.
  const bool nextWet = faWetDecision(raw, sensorOn, sensorOff, wet);
  wet = nextWet;
  if (wet) lastWetMs = now;
  if (mode == FA_MODE_TEST || wet) {
    alarmOn = true;
  } else if (alarmOn && now - lastWetMs >= (unsigned long)delayS * 1000UL) {
    alarmOn = false;
  }
  faBuzzerLevel(wet, alarmOn, mode, redOn, greenOn, buzzerOn);
  if (!faGreenAllowed(wet, alarmOn, sensorFault)) greenOn = false;
  digitalWrite(PIN_LED_RED, redOn ? HIGH : LOW);
  digitalWrite(PIN_LED_GREEN, greenOn ? HIGH : LOW);
  digitalWrite(PIN_BUZZER, buzzerOn ? HIGH : LOW);
}

static void samplePower(unsigned long dtMs) {
  if (inaOk) {
    busV = ina.getBusVoltage_V();
    milliAmp = ina.getCurrent_mA();
    milliWatt = busV * milliAmp;
    energyWh += faEnergyIncrementWh(busV, milliAmp, dtMs);
  }
  hist[histHead].t_s = millis() / 1000UL;
  hist[histHead].mw = inaOk ? milliWatt : -1.0f;
  hist[histHead].wet = wet;
  histHead = (histHead + 1) % HIST_LEN;
  if (histCount < HIST_LEN) ++histCount;
}

// mqtt.h dipakai di sini, setelah semua global dan formatter status tersedia.
#include "mqtt.h"

static void refreshLcd() {
  if (!lcdOk || !lcd) return;
  char line[LCD_COLUMNS + 1];
  char text[LCD_COLUMNS + 1];

  faPadRow("FLOODALERT SYSTEM", line, sizeof(line), LCD_COLUMNS);
  lcd->setCursor(0, 0);
  lcd->print(line);

  const char *status = sensorFault ? "SENSOR?" : (alarmOn ? "AIR TINGGI!" : "STATUS: AMAN");
  faPadRow(status, line, sizeof(line), LCD_COLUMNS);
  lcd->setCursor(0, 1);
  lcd->print(line);

  snprintf(text, sizeof(text), "ADC:%4d  V:%4.2f", raw, volts);
  faPadRow(text, line, sizeof(line), LCD_COLUMNS);
  lcd->setCursor(0, 2);
  lcd->print(line);

  if (inaOk) snprintf(text, sizeof(text), "INA:%.2fV %4.0fmA", busV, milliAmp);
  else snprintf(text, sizeof(text), "INA: TIDAK ADA");
  faPadRow(text, line, sizeof(line), LCD_COLUMNS);
  lcd->setCursor(0, 3);
  lcd->print(line);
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
#if defined(FLOODALERT_TOKEN)
  snprintf(tokenValue, sizeof(tokenValue), "%s", FLOODALERT_TOKEN);
#else
  faFormatMacToken(mac, tokenValue, sizeof(tokenValue));
#endif
  Serial.print("Token dashboard: "); Serial.println(tokenValue);
  Serial.print("Enroll: curl -d t="); Serial.print(tokenValue);
  Serial.println(" http://floodalert.local/");

  prefs.begin("floodalert", false);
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
  energyWh = (double)prefs.getUInt("e_wh", 0) / 1000.0;

  // Bayang nilai tersimpan: persistState() hanya menulis kunci yang berubah.
  persistedOn = sensorOn;
  persistedOff = sensorOff;
  persistedDelay = delayS;
  persistedMode = mode;
  persistedEWh = (uint32_t)(energyWh * 1000.0);

  bootPhase = BOOT_WIFI;
  if (strlen(FLOODALERT_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(FLOODALERT_SSID, FLOODALERT_PASS);
    netState = NET_CONNECTING;
    netDeadlineMs = millis() + STA_TIMEOUT_MS;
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
    lcdFound = true;
  } else {
    Wire.beginTransmission(LCD_ADDR_ALT);
    if (Wire.endTransmission() == 0) {
      lcdAddr = LCD_ADDR_ALT;
      lcdFound = true;
    }
  }
  if (lcdFound) {
    lcd = new LiquidCrystal_I2C(lcdAddr, LCD_COLUMNS, LCD_ROWS);
    lcd->init();
    lcd->backlight();
    lcdOk = true;
  } else {
    Serial.println("LCD I2C tidak terdeteksi (0x27/0x3F)");
  }

  Wire.beginTransmission(INA_ADDR);
  if (Wire.endTransmission() == 0 && ina.begin()) {
    ina.setCalibration_32V_2A();  // WiFi menyala > 400 mA
    inaOk = true;
  } else {
    Serial.println("INA219 tidak terdeteksi; berjalan tanpa pengukuran daya");
  }

#if defined(FLOODALERT_ENABLE_MQTT) && defined(FLOODALERT_BROKER)
  mqttEnabled = strlen(FLOODALERT_BROKER) > 0 &&
                strcmp(FLOODALERT_BROKER, FA_BROKER_PLACEHOLDER) != 0;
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
  lastSensorMs = millis();
  lastPowerMs = lastSensorMs;
  lastLcdMs = lastSensorMs;
  lastSaveMs = lastSensorMs;
  Serial.println("FLOODALERT siap");
}

void loop() {
  const unsigned long now = millis();
  server.handleClient();
  otaHandle();
  mqttLoop();

  if (netState == NET_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      netState = NET_STA;
      registerMdns();
      Serial.print("IP: "); Serial.println(WiFi.localIP());
    } else if (now >= netDeadlineMs) {
      startAccessPoint();
    }
  }

  // Kumpulkan sub-sampel terpisah dalam waktu (bukan lima bacaan seketika)
  // agar median benar-benar menekan gangguan jaringan; loop() tetap non-blok.
  if (now - lastSubMs >= ADC_SUBSAMPLE_MS) {
    lastSubMs = now;
    adcWindow[adcIndex] =
        faApplySensorPolarity(analogRead(PIN_SENSOR), FLOODALERT_SENSOR_INVERT);
    adcIndex = (adcIndex + 1) % 5;
    if (adcCount < 5) ++adcCount;
  }

  if (now - lastSensorMs >= SENSOR_SAMPLE_MS) {
    lastSensorMs = now;
    sampleSensor();
  }
  if (now - lastPowerMs >= POWER_SAMPLE_MS) {
    const unsigned long dt = now - lastPowerMs;
    lastPowerMs = now;
    samplePower(dt);
  }
  if (now - lastLcdMs >= LCD_REFRESH_MS) {
    lastLcdMs = now;
    refreshLcd();
  }
  if (now - lastSaveMs >= SAVE_MS) {
    lastSaveMs = now;
    persistState();
  }
}
