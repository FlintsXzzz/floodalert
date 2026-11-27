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
  assert.match(mqtt, /#if defined\(FLOODALERT_ENABLE_MQTT\)/);
  assert.match(mqtt, /#endif\s*\/\/\s*FLOODALERT_ENABLE_MQTT/);
  assert.match(ino, /#if !defined\(FLOODALERT_ENABLE_MQTT\)/);
});

test('buffer 1536 B dan timeout TCP 2 s', () => {
  assert.match(mqtt, /FA_MQTT_BUFFER_SIZE = 1536u/);
  assert.match(mqtt, /FA_MQTT_TCP_TIMEOUT_S = 2u/);
});

test('LWT dipasang di dalam connect() sebelum CONNECT', () => {
  assert.match(mqtt, /static bool faMqttConnect\(\)/);
  assert.match(mqtt, /faMqttClient\.connect\([\s\S]*?faMqttWillTopic, 0, true, "offline"\)/);
});

test('tepat sembilan entitas discovery', () => {
  const block = logic.slice(logic.indexOf('static const FaMqttEntity kEntities[]'), logic.indexOf('if (count)'));
  const ids = [...block.matchAll(/^\s*\{"([a-z_]+)"/gm)].map((m) => m[1]);
  assert.deepEqual(ids.sort(), [...ENTITY_IDS].sort());
});

test('prefiks floodalert, tidak ada smartlux', () => {
  assert.doesNotMatch(mqtt + ino + logic, /smartlux/i);
  assert.match(logic, /const char \*prefix = "floodalert"/);
});

test('empat env PlatformIO dan broker TEST-NET-1', () => {
  const envs = [...ini.matchAll(/^\[env:(esp32dev(?:-mqtt|-ota|-mqtt-ota)?)\]$/gm)].map((m) => m[1]);
  assert.deepEqual(envs.sort(), ['esp32dev', 'esp32dev-mqtt', 'esp32dev-mqtt-ota', 'esp32dev-ota'].sort());
  assert.match(ini, /192\.0\.2\.10/);
});

test('CI menjaga plafon flash 90%', () => {
  assert.match(ci, /Flash/);
  assert.match(ci, /90\.0/);
});
