// Guard kontrak firmware FLOODALERT. Dijalankan dengan `node --test tests/repo/*.test.js`.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');
const ino = read('firmware/FLOODALERT/FLOODALERT.ino');
const webui = read('firmware/FLOODALERT/web_ui.h');

// Kontrak /api/status (20 kunci dasar + 15 kunci mode 4-level, alias MQTT untuk
// discovery) kini ditegakkan oleh golden byte-exact di tests/native
// (test_status_json + test_status_json4) yang mengerjakan interface
// faStatusJsonRender di status_json.h — bukan lagi scraping teks .ino di sini.

test('peta pin ESP32 sesuai kontrak', () => {
  for (const [name, pin] of [
    ['PIN_SENSOR', 34], ['PIN_LED_RED', 26], ['PIN_LED_GREEN', 27],
    ['PIN_BUZZER', 25], ['PIN_SDA', 21], ['PIN_SCL', 22],
  ]) {
    assert.match(ino, new RegExp(`static const int ${name} = ${pin};`));
  }
});

test('peta GPIO level firmware dan dashboard sama', () => {
  const sampling = read('firmware/FLOODALERT/level_sampling.h');
  const profile = read('firmware/FLOODALERT/pin_profile.h');
  const defaultPins = [32, 33, 34, 35];
  const minikitPins = [25, 18, 27, 32];
  // Satu sumber angka pin: pin_profile.h, bukan hardcode di level_sampling.h.
  assert.match(profile, /kDefault\[FA_LEVEL_COUNT\] = \{32, 33, 34, 35\};/);
  assert.match(profile, /kMinikit\[FA_LEVEL_COUNT\] = \{25, 18, 27, 32\};/);
  assert.match(profile, /FA_PINS_MINIKIT \? 3 : 2/, 'strobo: L4 MiniKit, L3 default');
  assert.match(profile, /VERIFIKASI:/,
    'marker VERIFIKASI pin_profile.h hilang — polaritas/titik sadap belum terukur (calibration §7)');
  assert.match(sampling, /static const int \*const LEVEL_PINS = faLevelPins\(LEVEL_PROFILE\);/);
  assert.match(sampling, /static const int LEVEL_STROBE_INDEX = faLevelStrobeIndex\(LEVEL_PROFILE\);/);
  assert.doesNotMatch(sampling, /PIN_LEVEL[1-4]/,
    'angka pin tidak boleh di-hardcode di level_sampling.h');
  assert.match(read('dashboard/src/domain/levels.ts'), /VERIFIKASI:/,
    'marker VERIFIKASI levels.ts hilang — urutan wiring belum terukur (calibration §7)');
  // Glue hanya membaca pin lalu meneruskan hasil bridge murni; seluruh
  // keputusan (polaritas, filter, histeresis, fault, alarm) ada di logic4.h.
  const logic4 = read('firmware/FLOODALERT/logic4.h');
  assert.match(sampling, /rawHigh\[i\] = digitalRead\(LEVEL_PINS\[i\]\) == HIGH;/);
  assert.match(sampling, /cfg\[i\]\.invert = faLevelInvert\(LEVEL_PROFILE, i\);/);
  assert.match(sampling, /faLevelRuntimeInit\(&levelRuntime, cfg, LEVEL_STROBE_INDEX,\s*FA_PULSE_WINDOW_MS, LEVEL_DEBOUNCE_NEED\);/);
  assert.match(sampling, /faLevelRuntimeUpdate\(\s*&levelRuntime, rawHigh, millis\(\), mode == FA_MODE_TEST, LEVEL_FAULT_HOLD_MS\)/);
  assert.match(sampling, /LEVEL_FAULT_HOLD_MS =\s*FA_PULSE_WINDOW_MS \+ LEVEL_DEBOUNCE_NEED \* LEVEL_SAMPLE_MS;/);
  assert.match(sampling, /levelActive\[i\] = r\.active\[i\];/);
  assert.match(sampling, /levelStatus = r\.status;/);
  assert.match(sampling, /levelWater = r\.water;/);
  assert.match(sampling, /sensorFault = r\.fault;/);
  assert.match(sampling, /wet = r\.wet;/);
  assert.match(sampling, /alarmOn = r\.alarm;/);
  // Mode 4-level tidak pernah meng-drive LED/buzzer (ADR-0002).
  assert.match(sampling, /redOn = false;/);
  assert.match(sampling, /greenOn = false;/);
  assert.doesNotMatch(sampling, /buzzerOn\s*=/);
  assert.doesNotMatch(sampling, /digitalWrite|pinMode/);
  // Keputusan murni di logic4.h.
  assert.match(logic4, /if \(i == strobeIndex\) \{\s*\n\s*faLevelFilterInitPulse\(&rt->filter\[i\], pulseWindowMs\);/,
    'kanal strobo harus memakai faLevelFilterInitPulse');
  assert.match(logic4, /faLevelFilterInitDebounced\(&rt->filter\[i\], debounceNeed\);/,
    'kanal non-strobo harus memakai faLevelFilterInitDebounced');
  assert.match(logic4, /faInputActive\(rawHigh\[i\], &rt->cfg\[i\]\)/);
  assert.match(logic4, /faLevelFilterUpdate\(&rt->filter\[i\], act, nowMs\)/);
  assert.match(logic4, /out\.fault = faFaultHoldUpdate\(&rt->faultHold, faLevelFault\(&out\.active\),\s*nowMs, faultHoldMs\);/);
  assert.match(logic4, /out\.alarm = faWarningAlarm\(out\.status\) \|\| testMode;/);
  const includeAt = ino.indexOf('#include "level_sampling.h"');
  assert.ok(includeAt >= 0, 'include level_sampling.h tidak ditemukan');
  for (const marker of [
    'static const unsigned int LEVEL_DEBOUNCE_NEED = 3u;',
    'static int mode = FA_MODE_AUTO;',
    'static bool sensorFault = true;',
    'static bool wet = false;',
    'static bool alarmOn = false;',
    'static bool redOn = false;',
    'static bool greenOn = false;',
    'static bool levelActive[FA_LEVEL_COUNT]',
    'static int levelWater = 0;',
    'static int levelStatus = FA_NORMAL;',
  ]) {
    const at = ino.indexOf(marker);
    assert.ok(at >= 0 && at < includeAt, `urutan include salah: "${marker}" harus sebelum level_sampling.h`);
  }

  const levels = read('dashboard/src/domain/levels.ts');
  const dashboardPairs = (label) => {
    const body = levels.match(new RegExp(`CHANNEL_GPIO_${label}[^=]*= \\{([^}]+)\\}`));
    assert.ok(body, `CHANNEL_GPIO_${label} tidak ditemukan di levels.ts`);
    return [...body[1].matchAll(/(\d+)\s*:\s*(\d+)/g)]
      .map((m) => [Number(m[1]), Number(m[2])]);
  };
  assert.deepEqual(dashboardPairs('DEFAULT'), defaultPins.map((pin, idx) => [idx + 1, pin]),
    'CHANNEL_GPIO_DEFAULT harus sama dengan profil default firmware');
  assert.deepEqual(dashboardPairs('MINIKIT'), minikitPins.map((pin, idx) => [idx + 1, pin]),
    'CHANNEL_GPIO_MINIKIT harus sama dengan profil MiniKit firmware');
});

test('kunci status lama (p_mw, e_wh) dan NVS e_wh dihapus', () => {
  assert.doesNotMatch(ino, /p_mw/, 'kunci status p_mw harus dihapus');
  assert.doesNotMatch(ino, /e_wh/, 'kunci status/NVS e_wh harus dihapus');
});

test('kunci NVS persisten', () => {
  for (const key of ['sensor_on', 'sensor_off', 'delay_s', 'mode']) {
    assert.match(ino, new RegExp(`prefs\\.(?:put|get)[A-Za-z]+\\("${key}"`));
  }
});

test('batas PROGMEM dan urutan literal terjaga', () => {
  const literals = [...webui.matchAll(/R"slx\(([\s\S]*?)\)slx"/g)].map((m) => m[1]);
  assert.equal(literals.length, 2);
  assert.ok(Buffer.byteLength(literals[0]) <= 8192, 'INDEX_HTML melebihi 8192 B');
  assert.ok(Buffer.byteLength(literals[1]) <= 4096, 'CHART_HTML melebihi 4096 B');
  const indexAt = webui.indexOf('INDEX_HTML[] PROGMEM = R"slx(');
  const chartAt = webui.indexOf('CHART_HTML[] PROGMEM = R"slx(');
  assert.ok(indexAt >= 0 && chartAt > indexAt, 'INDEX_HTML harus literal pertama');
});

test('web_ui.h bebas telemetri daya dan CHART_HTML memakai kolom sensor', () => {
  assert.doesNotMatch(webui, /p_mw|e_wh|INA219/,
    'web_ui.h tidak boleh memuat telemetri daya/energi');
  const chart = webui.slice(webui.indexOf('CHART_HTML[] PROGMEM = R"slx('));
  for (const field of ['x.raw', 'x.v', 'x.wet']) {
    assert.ok(chart.includes(field), `CHART_HTML harus memakai ${field}`);
  }
});

test('loop() tidak memakai delay()', () => {
  const at = ino.indexOf('void loop()');
  assert.ok(at >= 0, 'loop() tidak ditemukan');
  const loop = ino.slice(at);
  assert.doesNotMatch(loop, /\bdelay\s*\(/);
});

test('INA219 dihapus sepenuhnya dari firmware runtime', () => {
  assert.doesNotMatch(ino, /INA219/, 'INA219 harus dihapus dari firmware');
  assert.doesNotMatch(ino, /inaOk/, 'inaOk harus dihapus dari firmware');
});

test('flag inversi sensor hadir', () => {
  assert.match(ino, /FLOODALERT_SENSOR_INVERT/);
});

test('cookie dan gerbang aksi 300 ms', () => {
  assert.match(ino, /"floodalert_auth"/);
  assert.match(ino, /ACTION_GATE_MS = 300UL/);
  assert.equal((ino.match(/!authorized\(\) \|\| !actionAllowed\(\)/g) || []).length, 2);
  const config = ino.slice(ino.indexOf('static void handleConfig('), ino.indexOf('static void startAccessPoint('));
  assert.ok(config.indexOf('faValidDelaySeconds') < config.indexOf('actionAllowed()'),
    'validasi harus terjadi sebelum gerbang laju');
});

test('gangguan sensor tidak mematikan peringatan bahaya', () => {
  const at = ino.indexOf('static void sampleSensor()');
  assert.ok(at >= 0, 'sampleSensor() tidak ditemukan');
  const end = ino.indexOf('static void refreshLcd()', at);
  assert.ok(end > at, 'sampleSensor() harus diakhiri sebelum refreshLcd()');
  const body = ino.slice(at, end);
  assert.doesNotMatch(body, /buzzerOn\s*=\s*false/,
    'gangguan sensor tidak boleh mematikan buzzer');
  assert.doesNotMatch(body, /if\s*\(\s*sensorFault\s*\)/,
    'keputusan alarm harus dihitung dari ambang, bukan dari status fault');
  assert.match(body, /faOutputPolicy\(/);
  const order = ['faNextSensorState', 'faWetDecision', 'faNextAlarm',
    'faOutputPolicy(', 'digitalWrite(PIN_LED_RED'];
  let prev = -1;
  for (const needle of order) {
    const atNeedle = body.indexOf(needle);
    assert.ok(atNeedle > prev, `urutan sampleSensor() salah pada ${needle}`);
    prev = atNeedle;
  }
});

test('kunci state mesin terhubung ke log Serial', () => {
  const mqtt = read('firmware/FLOODALERT/mqtt.h');
  for (const key of ['faSensorStateKey', 'faAlarmStateKey', 'faNetStateKey',
    'faPersistStateKey', 'faAuthStateKey', 'faOtaStateKey', 'faLcdStateKey']) {
    assert.match(ino, new RegExp(key + '\\('), `${key} harus dipakai di .ino`);
  }
  assert.match(mqtt, /faMqttStateKey\(/, 'faMqttStateKey harus dipakai di mqtt.h');
  assert.match(ino, /Serial\.print\("STATE /, 'transisi state harus tercatat ke Serial');
});

test('mqttEnabled memakai faMqttConfigured', () => {
  assert.match(ino, /mqttEnabled = faMqttConfigured\(FLOODALERT_BROKER\);/);
});

test('handleStatus mengirim 500 saat builder gagal', () => {
  const handler = ino.slice(ino.indexOf('static void handleStatus('), ino.indexOf('static void handleHistory('));
  assert.match(handler, /faStatusJsonRender\(&snap, body, sizeof\(body\), false\)/);
  assert.match(handler, /server\.send\(500, "text\/plain; charset=utf-8"/);
});

test('handleStatus menyembunyikan identitas jaringan dari pembaca anonim', () => {
  const handler = ino.slice(ino.indexOf('static void handleStatus('), ino.indexOf('static void handleHistory('));
  // Jalur publik memakai renderer redaksi; hanya request terotorisasi
  // (requestAuthorized, senyap: tidak mengirim 401) yang melihat ssid/ip/device_id.
  assert.match(handler, /requestAuthorized\(\)/);
  assert.match(handler, /faStatusJsonRenderPublic\(&snap, body, sizeof\(body\), false\)/);
  assert.doesNotMatch(handler, /(?<!request)authorized\(\)/,
    'handleStatus tidak boleh memakai authorized() yang mengirim 401 untuk request publik');
});

test('riwayat di-stream tanpa buffer statis', () => {
  const history = ino.slice(ino.indexOf('static void handleHistory()'), ino.indexOf('static void handleChart()'));
  assert.ok(history.includes('server.setContentLength(CONTENT_LENGTH_UNKNOWN)'));
  assert.ok(history.includes('server.send(200, "application/json", "")'));
  assert.ok(history.includes('server.sendContent("[")'));
  assert.ok(history.includes('server.sendContent("]")'));
  assert.ok(!history.includes('static char body[4096]'));
  assert.ok(!history.includes('faAppendf'));
});

test('export CSV di-stream tanpa buffer statis', () => {
  const exp = ino.slice(ino.indexOf('static void handleExport()'), ino.indexOf('static void handleChart()'));
  assert.ok(exp.includes('server.setContentLength(CONTENT_LENGTH_UNKNOWN)'));
  assert.ok(exp.includes('server.send(200, "text/csv; charset=utf-8", "")'));
  assert.ok(exp.includes('server.sendContent("t,raw,v,wet\\n")'));
  assert.ok(!exp.includes('static char body[4096]'));
});

test('riwayat sensor memakai kolom t,raw,v,wet,level tanpa mw atau NA', () => {
  const history = ino.slice(ino.indexOf('static void handleHistory()'), ino.indexOf('static void handleChart()'));
  assert.ok(history.includes('%s{\\"t\\":%lu,\\"raw\\":%d,\\"v\\":%.3f,\\"wet\\":%s,\\"level\\":%u}'),
    'format JSON riwayat harus memakai kolom t,raw,v,wet,level');
  assert.ok(history.includes('(unsigned)hist[idx].level'), 'level baris riwayat harus dikirim');
  assert.ok(!history.includes('mw'), 'kolom riwayat mw harus dihapus');
  assert.ok(!history.includes('NA'), 'sentinel NA tidak boleh dipakai');

  // Level dihitung sekali saat sampel, memakai derivasi yang sama dengan status live.
  const sample = ino.slice(ino.indexOf('static void sampleHistory()'), ino.indexOf('#include "mqtt.h"'));
  assert.ok(sample.includes('hist[histHead].level = (uint8_t)faHistoryLevel(levelWater, wet);'),
    'mode 4-level harus memakai levelWater (skala air yang sama dengan /api/status)');
  assert.ok(sample.includes('hist[histHead].level = (uint8_t)faHistoryLevel(0, wet);'),
    'mode satu-level: basah dipetakan ke L1');
  assert.ok(ino.includes('uint8_t level;'), 'HistSample harus menyimpan level');
});

test('export CSV memakai kolom t,raw,v,wet tanpa mw atau NA', () => {
  const exp = ino.slice(ino.indexOf('static void handleExport()'), ino.indexOf('static void handleChart()'));
  assert.ok(exp.includes('server.sendContent("t,raw,v,wet\\n")'), 'header CSV harus t,raw,v,wet');
  assert.ok(!exp.includes('mw'), 'kolom CSV mw harus dihapus');
  assert.ok(!exp.includes('NA'), 'sentinel NA tidak boleh dipakai');
});
