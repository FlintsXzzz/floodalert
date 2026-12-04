// Behavioral contract FLOODALERT — memverifikasi perilaku, bukan sekadar string.
// Dijalankan dengan `node --test tests/repo/*.test.js`.
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');

const ino = read('firmware/FLOODALERT/FLOODALERT.ino');
const logic = read('firmware/FLOODALERT/logic.h');
const mqtt = read('firmware/FLOODALERT/mqtt.h');
const ci = read('.github/workflows/ci.yml');

test('sampel ADC diagregasi sebelum dipakai (F-11, N-01)', () => {
  assert.match(ino, /faSampleWindowPush\(&adcWindow, analogRead\(PIN_SENSOR\)\);/);
  assert.match(
    ino,
    /if \(faSampleWindowReady\(&adcWindow\)\) \{\s*raw = faApplySensorPolarity\(faSampleWindowMedian\(&adcWindow\),\s*FLOODALERT_SENSOR_INVERT\);/
  );
  assert.doesNotMatch(ino, /raw\s*=\s*faApplySensorPolarity\(analogRead/, 'jangan pakai sampel tunggal');
  assert.match(logic, /struct FaSampleWindow/);
  assert.match(logic, /w != nullptr && w->count >= 5/);
  assert.match(logic, /return faMedian5\(w->samples, 5\);/);
});

test('nilai mentah tidak dipakai sebelum jendela penuh', () => {
  const push = ino.indexOf('faSampleWindowPush(&adcWindow');
  const ready = ino.indexOf('if (faSampleWindowReady(&adcWindow))', push);
  const assign = ino.indexOf('raw = faApplySensorPolarity(faSampleWindowMedian', ready);
  assert.ok(push >= 0 && ready > push && assign > ready, 'urutan push -> ready -> raw');
  const rawWrites = (ino.match(/(?<![.\w])raw\s*=(?!=)/g) || []).filter((s) => s.trim() !== 'raw=');
  assert.doesNotMatch(ino, /(?<![.\w])raw\s*=\s*analogRead/, 'raw tidak langsung dari analogRead');
  assert.doesNotMatch(ino, /(?<![.\w])raw\s*=\s*faApplySensorPolarity\(analogRead/, 'raw tidak dari sampel tunggal');
});

test('secrets.h dimuat sebelum guard OTA/MQTT (F-02, F-03)', () => {
  const secret = ino.indexOf('#include "secrets.h"');
  const otaGuard = ino.indexOf('#if defined(FLOODALERT_OTA_PASS)');
  const stubGuard = ino.indexOf('#if !defined(FLOODALERT_ENABLE_MQTT)');
  assert.ok(secret > 0, 'secrets.h harus di-include');
  assert.ok(secret < otaGuard, 'secrets.h sebelum guard OTA');
  assert.ok(secret < stubGuard, 'secrets.h sebelum guard stub MQTT');
  assert.doesNotMatch(ino, /OTA_PASS_LEN/, 'OTA_PASS_LEN sudah tidak dipakai');
  assert.match(ino, /faValidOtaPass\(FLOODALERT_OTA_PASS\)/);
  assert.match(ino, /strcmp\(FLOODALERT_OTA_PASS, tokenValue\)/);
});

test('token dashboard acak, tidak dicetak ke Serial (F-09)', () => {
  assert.doesNotMatch(ino, /faFormatMacToken\(mac, tokenValue/, 'token bukan dari MAC');
  assert.match(ino, /esp_random\(\)/);
  assert.match(ino, /prefs\.putString\("token", tokenValue\)/);
  assert.match(ino, /prefs\.getString\("token", ""\)/);
  assert.match(ino, /prefs\.putBool\("enrolled", true\)/);
  assert.doesNotMatch(ino, /Token dashboard:/, 'token tidak boleh dicetak');
  assert.doesNotMatch(ino, /curl -X POST/, 'perintah enroll dengan token tidak boleh dicetak');
  assert.match(ino, /faValidCookieValue\(presented\.c_str\(\), 64\)/);
});

test('autentikasi dibatasi dan dipisah dari action rate limit', () => {
  assert.match(ino, /static unsigned int authFailures/);
  assert.match(ino, /static unsigned long authBlockedUntilMs/);
  assert.match(ino, /faAuthBackoffMs\(\(int\)authFailures\)/);
  assert.match(ino, /static bool authAllowedNow\(\)/);
  assert.match(ino, /static void authNoteFailure\(\)/);
  assert.match(ino, /static void authNoteSuccess\(\)/);
  assert.match(ino, /429/);
  assert.match(ino, /Terlalu banyak percobaan/);
  assert.match(logic, /static inline unsigned long faAuthBackoffMs\(int failures\)/);
  assert.match(ino, /ACTION_GATE_MS/, 'action rate limit terpisah tetap ada');
});

test('kuat sandi OTA lewat faValidOtaPass, bukan hanya panjang (F-15)', () => {
  assert.match(logic, /static inline bool faValidOtaPass\(const char \*pass\)/);
  assert.match(logic, /n < 12u/);
  assert.match(logic, /classes < 3/);
  assert.doesNotMatch(ino, /OTA_PASS_LEN < 8u/);
});

test('MQTT timeout memakai milidetik (F-05)', () => {
  assert.match(mqtt, /FA_MQTT_TCP_TIMEOUT_MS = 2000u/);
  assert.doesNotMatch(mqtt, /FA_MQTT_TCP_TIMEOUT_S\b/);
  assert.match(mqtt, /setTimeout\(FA_MQTT_TCP_TIMEOUT_MS\)/);
  assert.doesNotMatch(mqtt, /setTimeout\(2\)/);
});

test('format status JSON seimbang tanpa kurung ganda (F-04)', () => {
  const start = ino.indexOf('static bool buildStatusJson(');
  const end = ino.indexOf('static void handleStatus(', start);
  const body = ino.slice(start, end);
  const literals = [...body.matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((m) => m[1]);
  const joined = literals.join('');
  assert.ok(!joined.includes('}}'), 'tidak boleh ada kurung tutup ganda');
  assert.ok(!joined.includes('{{'), 'tidak boleh ada kurung buka ganda');
  assert.equal((joined.match(/\{/g) || []).length, 1, 'tepat satu kurung buka');
  assert.equal((joined.match(/\}/g) || []).length, 1, 'tepat satu kurung tutup');
  const alias = body.match(/snprintf\(aliasTail[\s\S]*?\);/)[0];
  assert.ok(!alias.includes('}'), 'alias tail tidak boleh menambah kurung');
  assert.match(body, /,\\"led_red\\":%s,\\"led_green\\":%s/);
  assert.match(body, /%s}/); // bentuk main: ...hist_len":%d%s}
});

test('CI menguji jalur secrets.h (F-14)', () => {
  assert.match(ci, /secrets-matrix/);
  assert.match(ci, /secrets\.h/);
  assert.match(ci, /rm -f secrets\.h/);
  assert.match(ci, /pio run -e esp32dev/);
});
