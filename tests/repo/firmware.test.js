// Guard kontrak firmware FLOODALERT. Dijalankan dengan `node --test tests/repo/*.test.js`.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');
const ino = read('firmware/FLOODALERT/FLOODALERT.ino');

const EXPECTED_KEYS = [
  'sensor_raw', 'sensor_v', 'wet', 'alarm', 'sensor_fault', 'led', 'buzzer',
  'sensor_on', 'sensor_off', 'lcd', 'lcd_addr', 'uptime_s',
  'e_wh', 'p_mw', 'mode', 'delay_s', 'boot_phase', 'i2c_devices',
  'wifi_state', 'token_required', 'ota_enabled', 'mqtt_enabled', 'hist_len',
];

function statusKeys(source) {
  const start = source.indexOf('static void buildStatusJson(');
  let end = source.indexOf('static void buildMqttStatusJson(', start);
  if (end < 0) end = source.indexOf('static void handleStatus(', start);
  assert.ok(start >= 0 && end > start, 'buildStatusJson() tidak ditemukan');
  const body = source.slice(start, end);
  return [...new Set([...body.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]))].sort();
}

test('peta pin ESP32 sesuai kontrak', () => {
  for (const [name, pin] of [
    ['PIN_SENSOR', 34], ['PIN_LED_RED', 26], ['PIN_LED_GREEN', 27],
    ['PIN_BUZZER', 25], ['PIN_SDA', 21], ['PIN_SCL', 22],
  ]) {
    assert.match(ino, new RegExp(`static const int ${name} = ${pin};`));
  }
});

test('/api/status memancarkan tepat 23 kunci', () => {
  assert.deepEqual(statusKeys(ino), [...EXPECTED_KEYS].sort());
});

test('kunci NVS persisten', () => {
  for (const key of ['e_wh', 'sensor_on', 'sensor_off', 'delay_s', 'mode']) {
    assert.match(ino, new RegExp(`prefs\\.(?:put|get)[A-Za-z]+\\("${key}"`));
  }
});

test('batas PROGMEM dan urutan literal terjaga', () => {
  const literals = [...ino.matchAll(/R"slx\(([\s\S]*?)\)slx"/g)].map((m) => m[1]);
  assert.equal(literals.length, 2);
  assert.ok(Buffer.byteLength(literals[0]) <= 8192, 'INDEX_HTML melebihi 8192 B');
  assert.ok(Buffer.byteLength(literals[1]) <= 4096, 'CHART_HTML melebihi 4096 B');
  const indexAt = ino.indexOf('INDEX_HTML[] PROGMEM = R"slx(');
  const chartAt = ino.indexOf('CHART_HTML[] PROGMEM = R"slx(');
  assert.ok(indexAt >= 0 && chartAt > indexAt, 'INDEX_HTML harus literal pertama');
});

test('loop() tidak memakai delay()', () => {
  const at = ino.indexOf('void loop()');
  assert.ok(at >= 0, 'loop() tidak ditemukan');
  const loop = ino.slice(at);
  assert.doesNotMatch(loop, /\bdelay\s*\(/);
});

test('INA219 kalibrasi 32 V / 2 A dan jalur absen', () => {
  assert.match(ino, /setCalibration_32V_2A\(\)/);
  assert.match(ino, /INA219 tidak terdeteksi/);
  assert.match(ino, /\binaOk\b/);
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
  const end = ino.indexOf('static void samplePower(', at);
  const body = ino.slice(at, end);
  assert.doesNotMatch(body, /buzzerOn\s*=\s*false/,
    'fault branch tidak boleh mematikan buzzer');
  assert.doesNotMatch(body, /if\s*\(\s*sensorFault\s*\)/,
    'keputusan alarm harus dihitung dari ambang, bukan dari status fault');
  assert.match(body, /faBuzzerLevel\(/);
  assert.match(body, /faGreenAllowed\(/);
});

test('payload MQTT tidak mengandung kunci ganda', () => {
  const at = ino.indexOf('static void buildMqttStatusJson(');
  assert.ok(at >= 0, 'buildMqttStatusJson() tidak ditemukan');
  const end = ino.indexOf('#endif  // FLOODALERT_ENABLE_MQTT', at);
  const body = ino.slice(at, end);
  const baseKeys = statusKeys(ino);
  const keys = [...body.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]);
  assert.equal(keys.length, new Set(keys).size, 'kunci JSON MQTT harus unik');
  assert.ok(keys.every((k) => !baseKeys.includes(k)),
    'alias MQTT tidak boleh mengulang kunci dari buildStatusJson()');
});
