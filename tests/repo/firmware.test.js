// Guard kontrak firmware FLOODALERT. Dijalankan dengan `node --test tests/repo/*.test.js`.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');
const ino = read('firmware/FLOODALERT/FLOODALERT.ino');
const webui = read('firmware/FLOODALERT/web_ui.h');

// Kontrak /api/status: 20 kunci dasar (22 kunci lama dikurangi p_mw dan e_wh;
// sensor_fault dipertahankan sebagai penanda fault sensor) + 15 kunci Fase 2
// mode 4-level. "mode" muncul dua kali secara sah (top-level dan wifi.mode),
// jadi dihitung sekali di EXPECTED_KEYS.
const EXPECTED_KEYS = [
  'sensor_raw', 'sensor_v', 'wet', 'alarm', 'sensor_fault', 'led', 'buzzer',
  'sensor_on', 'sensor_off', 'lcd', 'lcd_addr', 'uptime_s',
  'mode', 'delay_s', 'boot_phase', 'i2c_devices',
  'wifi_state', 'ota_enabled', 'mqtt_enabled', 'hist_len',
  'device_id', 'online', 'water_level', 'sensors',
  'level_1', 'level_2', 'level_3', 'level_4',
  'status', 'timestamp', 'wifi', 'ssid', 'rssi', 'firmware', 'ip',
];

// Dua alias MQTT untuk entitas discovery; hanya dipakai saat mqttExtras true.
const MQTT_ALIASES = ['led_red', 'led_green'];

function statusKeys(source) {
  const start = source.indexOf('static bool buildStatusJson(');
  const end = source.indexOf('static void handleStatus(', start);
  assert.ok(start >= 0 && end > start, 'buildStatusJson() tidak ditemukan');
  const body = source.slice(start, end);
  const found = [...new Set([...body.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]))].sort();
  return found.filter((k) => !MQTT_ALIASES.includes(k));
}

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
  const firmwarePins = [1, 2, 3, 4].map((n) => {
    const m = sampling.match(new RegExp(`PIN_LEVEL${n} = (\\d+);`));
    assert.ok(m, `PIN_LEVEL${n} tidak ditemukan di level_sampling.h`);
    return Number(m[1]);
  });
  const strobeAlias = sampling.match(/PIN_LEVEL_STROBE = PIN_LEVEL(\d);/);
  assert.ok(strobeAlias, 'PIN_LEVEL_STROBE harus alias ke pin level strobo');
  const strobePin = firmwarePins[Number(strobeAlias[1]) - 1];
  assert.ok(firmwarePins.includes(strobePin), 'pin strobo harus salah satu pin level');
  assert.deepEqual(firmwarePins, [32, 33, 34, 35]);
  assert.equal(strobePin, 34, 'pin strobo harus GPIO34 (calibration §7)');
  assert.match(sampling, /VERIFIKASI:/,
    'marker VERIFIKASI level_sampling.h hilang — polaritas/titik sadap belum terukur (calibration §7)');
  assert.match(read('dashboard/src/domain/levels.ts'), /VERIFIKASI:/,
    'marker VERIFIKASI levels.ts hilang — urutan wiring belum terukur (calibration §7)');
  assert.equal(new Set(firmwarePins).size, 4, 'pin level harus unik');
  assert.match(sampling, /LEVEL_PINS\[FA_LEVEL_COUNT\] = \{PIN_LEVEL1, PIN_LEVEL2, PIN_LEVEL3, PIN_LEVEL4\};/);
  assert.doesNotMatch(sampling, /int pin;/, 'LevelChannel tidak boleh menyimpan salinan pin');
  // Baca/filter/bridge sampleLevels(): polaritas cfg, sumber waktu millis(),
  // dan assignment bridge ke global dikunci tekstual. Membalik cfg atau
  // memakai waktu konstan harus gagal di sini, bukan lolos ke build gated.
  assert.equal((sampling.match(/\{\{true\}, \{\}\}/g) || []).length, 4,
    'cfg semua kanal harus {true} (invert aktif-LOW sampai §7 terbukti)');
  assert.match(sampling, /faInputActive\(digitalRead\(LEVEL_PINS\[i\]\) == HIGH, &levelChannels\[i\]\.cfg\)/);
  assert.match(sampling, /faLevelFilterUpdate\(&levelChannels\[i\]\.filter, act, millis\(\)\)/);
  assert.match(sampling, /sensorFault = faLevelFault\(&levelActive\);/);
  assert.match(sampling, /wet = levelStatus != FA_NORMAL;/);
  assert.match(sampling, /alarmOn = \(levelStatus == FA_BAHAYA\) \|\| mode == FA_MODE_TEST;/);
  assert.match(sampling, /if \(LEVEL_PINS\[i\] == PIN_LEVEL_STROBE\) \{\s*\n\s*faLevelFilterInitPulse\(&ch\.filter, FA_PULSE_WINDOW_MS\);/,
    'kanal strobo harus memakai faLevelFilterInitPulse');
  assert.match(sampling, /\} else \{\s*\n\s*faLevelFilterInitDebounced\(&ch\.filter, LEVEL_DEBOUNCE_NEED\);/,
    'kanal non-strobo harus memakai faLevelFilterInitDebounced');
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
  const body = levels.match(/const CHANNEL_GPIO[^=]*= \{([^}]+)\}/);
  assert.ok(body, 'CHANNEL_GPIO tidak ditemukan di levels.ts');
  const dashboardPairs = [...body[1].matchAll(/(\d+)\s*:\s*(\d+)/g)]
    .map((m) => [Number(m[1]), Number(m[2])]);
  assert.deepEqual(dashboardPairs, firmwarePins.map((pin, idx) => [idx + 1, pin]),
    'CHANNEL_GPIO dashboard harus sama dengan LEVEL_PINS firmware per kanal');
});

test('/api/status memancarkan 35 kunci unik (termasuk kunci 4-level)', () => {
  assert.equal(EXPECTED_KEYS.length, 35);
  assert.deepEqual(statusKeys(ino), [...EXPECTED_KEYS].sort());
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

test('builder status mengembalikan false pada terpotongan', () => {
  const at = ino.indexOf('static bool buildStatusJson(');
  assert.ok(at >= 0, 'buildStatusJson() tidak ditemukan');
  const end = ino.indexOf('static void handleStatus(', at);
  const body = ino.slice(at, end);
  assert.doesNotMatch(body, /buildMqttStatusJson/, 'buildMqttStatusJson() harus dihapus');
  assert.match(body, /static bool buildStatusJson\(char \*buf, size_t size, bool mqttExtras\)/);
  assert.match(body, /if \(n < 0 \|\| \(size_t\)n >= size\) return false;/);
});

test('handleStatus mengirim 500 saat builder gagal', () => {
  const handler = ino.slice(ino.indexOf('static void handleStatus('), ino.indexOf('static void handleHistory('));
  assert.match(handler, /buildStatusJson\(body, sizeof\(body\), false\)/);
  assert.match(handler, /server\.send\(500, "text\/plain; charset=utf-8"/);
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

test('payload MQTT hanya menggandakan kunci mode (wifi.mode)', () => {
  const at = ino.indexOf('static bool buildStatusJson(');
  assert.ok(at >= 0, 'buildStatusJson() tidak ditemukan');
  const end = ino.indexOf('static void handleStatus(', at);
  const body = ino.slice(at, end);
  const keys = [...body.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]);
  const duplicates = [...new Set(keys.filter((k, i) => keys.indexOf(k) !== i))];
  // "mode" memang muncul dua kali: kunci top-level dan kunci di dalam objek wifi.
  assert.deepEqual(duplicates, ['mode'], 'kunci JSON MQTT tidak boleh duplikat selain wifi.mode');
  for (const alias of MQTT_ALIASES) {
    assert.ok(keys.includes(alias), `alias MQTT ${alias} harus ada`);
  }
});

test('builder status memakai dua alias MQTT LED saja', () => {
  const at = ino.indexOf('static bool buildStatusJson(');
  assert.ok(at >= 0, 'buildStatusJson() tidak ditemukan');
  const end = ino.indexOf('static void handleStatus(', at);
  const body = ino.slice(at, end);
  assert.match(body, /led_red/);
  assert.match(body, /led_green/);
  assert.doesNotMatch(body, /power_mw/, 'alias MQTT power_mw harus dihapus');
  assert.doesNotMatch(body, /energy_wh/, 'alias MQTT energy_wh harus dihapus');
});

test('riwayat sensor memakai kolom t,raw,v,wet tanpa mw atau NA', () => {
  const history = ino.slice(ino.indexOf('static void handleHistory()'), ino.indexOf('static void handleChart()'));
  assert.ok(history.includes('%s{\\"t\\":%lu,\\"raw\\":%d,\\"v\\":%.3f,\\"wet\\":%s}'),
    'format JSON riwayat harus memakai kolom t,raw,v,wet');
  assert.ok(!history.includes('mw'), 'kolom riwayat mw harus dihapus');
  assert.ok(!history.includes('NA'), 'sentinel NA tidak boleh dipakai');
});

test('export CSV memakai kolom t,raw,v,wet tanpa mw atau NA', () => {
  const exp = ino.slice(ino.indexOf('static void handleExport()'), ino.indexOf('static void handleChart()'));
  assert.ok(exp.includes('server.sendContent("t,raw,v,wet\\n")'), 'header CSV harus t,raw,v,wet');
  assert.ok(!exp.includes('mw'), 'kolom CSV mw harus dihapus');
  assert.ok(!exp.includes('NA'), 'sentinel NA tidak boleh dipakai');
});
