// Guard opt-in MQTT/OTA dan matriks build PlatformIO.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');
const mqtt = read('firmware/FLOODALERT/mqtt.h');
const ino = read('firmware/FLOODALERT/FLOODALERT.ino');
const logic = read('firmware/FLOODALERT/logic.h');
const ini = read('firmware/FLOODALERT/platformio.ini');
const ci = read('.github/workflows/ci.yml');

const ENTITY_IDS = [
  'alarm', 'wet', 'sensor_raw', 'sensor_v', 'led_red', 'led_green',
  'buzzer', 'power_mw', 'energy_wh',
];

test('MQTT benar-benar opt-in', () => {
  assert.match(mqtt, /^#if defined\(FLOODALERT_ENABLE_MQTT\)\s*$/m);
  assert.match(mqtt, /^#endif\s*\/\/\s*FLOODALERT_ENABLE_MQTT\s*$/m);
  const gateAt = mqtt.indexOf('#if defined(FLOODALERT_ENABLE_MQTT)');
  const endAt = mqtt.lastIndexOf('#endif  // FLOODALERT_ENABLE_MQTT');
  const implAt = mqtt.indexOf('static bool faMqttConnect()');
  assert.ok(gateAt >= 0 && implAt > gateAt && implAt < endAt,
    'seluruh implementasi MQTT harus berada di dalam guard');
  assert.match(ino, /#if !defined\(FLOODALERT_ENABLE_MQTT\)/);
});

test('buffer 1536 B dan timeout TCP 2 s benar-benar dipakai', () => {
  assert.match(mqtt, /FA_MQTT_BUFFER_SIZE = 1536u/);
  assert.match(mqtt, /FA_MQTT_TCP_TIMEOUT_S = 2u/);
  assert.match(mqtt, /setBufferSize\(FA_MQTT_BUFFER_SIZE\)/);
  assert.match(mqtt, /setTimeout\(FA_MQTT_TCP_TIMEOUT_S\)/);
});

test('LWT dipasang di dalam connect() sebelum CONNECT', () => {
  const start = mqtt.indexOf('static bool faMqttConnect()');
  const end = mqtt.indexOf('// Dipanggil dari loop()');
  assert.ok(start >= 0 && end > start, 'faMqttConnect() tidak ditemukan');
  const fn = mqtt.slice(start, end);
  assert.equal((fn.match(/faMqttClient\.connect\(/g) || []).length, 1);
  assert.match(fn, /faMqttClient\.connect\([\s\S]*?faMqttWillTopic, 0, true, "offline"\)/);
});

test('tepat sembilan entitas discovery', () => {
  const blockStart = logic.indexOf('static const FaMqttEntity kEntities[]');
  assert.ok(blockStart >= 0, 'kEntities tidak ditemukan');
  const block = logic.slice(blockStart, logic.indexOf('if (count)', blockStart));
  const ids = [...block.matchAll(/^\s*\{"([a-z_]+)"/gm)].map((m) => m[1]);
  assert.deepEqual(ids.sort(), [...ENTITY_IDS].sort());
});

test('prefiks floodalert, kontrak topik, tanpa smartlux', () => {
  assert.doesNotMatch(mqtt + ino + logic, /smartlux/i);
  assert.match(logic, /const char \*prefix = "floodalert"/);
  assert.match(logic, /FA_MQTT_TOPIC_STATE_SUFFIX "\/state"/);
  assert.match(logic, /FA_MQTT_TOPIC_LWT_SUFFIX "\/will"/);
  assert.match(logic, /"\%s\/\%s\/\%s\/config"/);
});

test('tepat empat env PlatformIO dan broker TEST-NET-1 di flag build', () => {
  const allEnvs = ini.match(/^\[env:/gm) || [];
  assert.equal(allEnvs.length, 4);
  const envs = [...ini.matchAll(/^\[env:(esp32dev(?:-mqtt|-ota|-mqtt-ota)?)\]$/gm)].map((m) => m[1]);
  assert.deepEqual(envs.sort(), ['esp32dev', 'esp32dev-mqtt', 'esp32dev-mqtt-ota', 'esp32dev-ota'].sort());
  assert.equal((ini.match(/-DFLOODALERT_BROKER='"192\.0\.2\.10"'/g) || []).length, 2);
});

test('CI menjaga plafon flash 90% di setiap env', () => {
  assert.equal((ci.match(/p > 90\.0/g) || []).length, 4);
  assert.match(ci, /test "\$pct" -le 90/);
});
