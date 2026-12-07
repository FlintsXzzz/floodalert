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
  'alarm', 'wet', 'sensor_raw', 'sensor_v', 'led_red', 'led_green', 'buzzer',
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

test('buffer 1536 B dan timeout TCP 2000 ms benar-benar dipakai', () => {
  assert.match(mqtt, /FA_MQTT_BUFFER_SIZE = 1536u/);
  assert.match(mqtt, /FA_MQTT_TCP_TIMEOUT_MS = 2000u/);
  assert.match(mqtt, /setBufferSize\(FA_MQTT_BUFFER_SIZE\)/);
  assert.match(mqtt, /setTimeout\(FA_MQTT_TCP_TIMEOUT_MS\)/);
});

test('LWT dipasang di dalam connect() sebelum CONNECT', () => {
  const start = mqtt.indexOf('static bool faMqttConnect()');
  const end = mqtt.indexOf('// Dipanggil dari loop()');
  assert.ok(start >= 0 && end > start, 'faMqttConnect() tidak ditemukan');
  const fn = mqtt.slice(start, end);
  assert.equal((fn.match(/faMqttClient\.connect\(/g) || []).length, 1);
  assert.match(fn, /faMqttClient\.connect\([\s\S]*?faMqttWillTopic, 0, true, "offline"\)/);
});

test('tepat tujuh entitas discovery', () => {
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
  assert.match(logic, /"\%s\/\%s\/\%s\/\%s\/config"/);
});

test('tepat empat env PlatformIO dan broker TEST-NET-1 di flag build', () => {
  const allEnvs = ini.match(/^\[env:/gm) || [];
  assert.equal(allEnvs.length, 4);
  const envs = [...ini.matchAll(/^\[env:(esp32dev(?:-mqtt|-ota|-mqtt-ota)?)\]$/gm)].map((m) => m[1]);
  assert.deepEqual(envs.sort(), ['esp32dev', 'esp32dev-mqtt', 'esp32dev-mqtt-ota', 'esp32dev-ota'].sort());
  assert.equal((ini.match(/-DFLOODALERT_BROKER='"192\.0\.2\.10"'/g) || []).length, 2);
});

test('CI menjaga plafon flash 90% di setiap env', () => {
  // Satu pemeriksaan untuk empat env default, satu untuk build 4-level.
  assert.equal((ci.match(/p > 90\.0/g) || []).length, 2);
  assert.match(ci, /test "\$pct" -le 90/);
});

test('CI membangun mode 4-level di kedua toolchain', () => {
  assert.match(ci, /compiler\.cpp\.extra_flags=-DFLOODALERT_MODE_4LEVEL/);
  assert.match(ci, /PLATFORMIO_BUILD_FLAGS=-DFLOODALERT_MODE_4LEVEL/);
});

test('MQTT opsional: kredensial terpisah, TLS terverifikasi, client id non-MAC', () => {
  assert.match(mqtt, /FLOODALERT_MQTT_USER/);
  assert.match(mqtt, /FLOODALERT_MQTT_PASS/);
  assert.match(mqtt, /faMqttClient\.connect\(faMqttClientId, FA_MQTT_USER, FA_MQTT_PASS/);
  // Default tanpa kredensial tetap mode broker plaintext tes.
  assert.match(mqtt, /static const char \*const FA_MQTT_USER = nullptr/);
  assert.match(mqtt, /FA_MQTT_PORT = 1883u/);
  // TLS wajib memverifikasi CA; setInsecure tidak pernah dipakai.
  assert.match(mqtt, /#if defined\(FLOODALERT_MQTT_TLS\)/);
  assert.match(mqtt, /setCACert\(FA_MQTT_CA_CERT\)/);
  assert.doesNotMatch(mqtt, /setInsecure\(/);
  assert.match(mqtt, /FA_MQTT_PORT = 8883u/);
  // Client id acak per boot, bukan MAC, dan token dashboard tidak dipakai.
  assert.match(mqtt, /floodalert-%08" PRIx32 "%08" PRIx32 "%08" PRIx32 "%08" PRIx32/);
  assert.doesNotMatch(mqtt, /snprintf\(faMqttClientId, sizeof\(faMqttClientId\), "floodalert-%s"/);
  assert.doesNotMatch(mqtt, /tokenValue|FA_MQTT_USER\[\] = FLOODALERT_TOKEN/);
});

test('M-16 nilai balik publish() status online LWT diperiksa, tidak diabaikan', () => {
  const start = mqtt.indexOf('static bool faMqttConnect()');
  const end = mqtt.indexOf('// Dipanggil dari loop()');
  assert.ok(start >= 0 && end > start, 'faMqttConnect() tidak ditemukan');
  const fn = mqtt.slice(start, end);
  // Nilai balik publish dicek; topic, payload "online", retained tidak berubah.
  assert.match(fn, /if \(!faMqttClient\.publish\(faMqttWillTopic, "online", true\)\)/);
  // Kegagalan disurfacekan (pola failures / return bool), tidak senyap.
  assert.match(fn, /failures/);
  // Tidak ada lagi pemanggilan publish LWT online yang diabaikan polos.
  assert.doesNotMatch(fn, /^\s*faMqttClient\.publish\(faMqttWillTopic, "online", true\);\s*$/m);
  // Semantik will-topic LWT connect() tidak berubah.
  assert.match(fn, /faMqttWillTopic, 0, true, "offline"/);
  // Kontrak: faMqttAnnounce (bool) dan faMqttConnect (bool); connect gagal bila
  // publish online atau pengumuman discovery gagal, lalu disconnect.
  assert.match(mqtt, /static bool faMqttAnnounce\(\)/);
  assert.match(fn, /if \(!faMqttAnnounce\(\)\) \+\+failures;/);
  assert.match(fn, /faMqttClient\.disconnect\(\);/);
  assert.match(fn, /return false;/);
  const announce = mqtt.slice(mqtt.indexOf('static bool faMqttAnnounce()'),
                               mqtt.indexOf('// LWT dipasang'));
  assert.match(announce, /\+\+failures; continue;/);
  assert.match(announce, /return failures == 0;/);
  assert.match(announce, /count - \(size_t\)failures/);
  assert.doesNotMatch(announce, /Serial\.print\(count\)/);
  assert.match(mqtt, /static bool faMqttConnect\(\)/);
});

test('M-16 nilai balik publish() telemetri diperiksa, tidak diabaikan', () => {
  const start = mqtt.indexOf('static void mqttLoop()');
  assert.ok(start >= 0, 'mqttLoop() tidak ditemukan');
  const fn = mqtt.slice(start);
  // Panggilan faStatusJsonRender dengan alias MQTT; hanya-publish-bila-render-true dipertahankan.
  assert.match(fn, /if \(faStatusJsonRender\(&snap, payload, sizeof\(payload\), true\)\)/);
  const gateAt = fn.indexOf('if (faStatusJsonRender(&snap, payload, sizeof(payload), true))');
  const pubAt = fn.indexOf('faMqttClient.publish(faMqttTeleTopic, payload)');
  assert.ok(gateAt >= 0 && pubAt > gateAt, 'publish telemetri harus di dalam gerbang faStatusJsonRender');
  // Sukses hanya bila publish() true; hasilnya diperiksa, tidak diabaikan.
  assert.match(fn, /if \(!faMqttClient\.publish\(faMqttTeleTopic, payload\)\)/);
  assert.doesNotMatch(fn, /^\s*faMqttClient\.publish\(faMqttTeleTopic, payload\);\s*$/m);
  // Kegagalan disurfacekan (pola failures / return bool), tidak senyap.
  assert.match(fn, /failures/);
  // Topic + payload tidak berubah; JSON tidak ditulis ulang.
  assert.match(fn, /faMqttTeleTopic/);
  assert.doesNotMatch(fn, /snprintf\(payload/);
});
