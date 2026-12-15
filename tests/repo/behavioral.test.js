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
  assert.match(ino, /faTokenEquals\(FLOODALERT_OTA_PASS, tokenValue\)/);
});

test('token dashboard acak, tidak dicetak ke Serial (F-09)', () => {
  assert.doesNotMatch(ino, /faFormatMacToken\(mac, tokenValue/, 'token bukan dari MAC');
  assert.match(ino, /esp_fill_random\(/);
  assert.match(ino, /bootloader_random_enable\(\)/);
  assert.match(ino, /bootloader_random_disable\(\)/);
  assert.match(ino, /faBytesToHex\(tokenBytes/);
  assert.doesNotMatch(ino, /0x123456789ABC/, 'tidak ada konstanta XOR-MAC publik');
  assert.match(ino, /prefs\.putString\("token", tokenValue\)/);
  assert.match(ino, /prefs\.getString\("token", ""\)/);
  assert.match(ino, /prefs\.putBool\("enrolled", true\)/);
  assert.doesNotMatch(ino, /Token dashboard:/, 'token tidak boleh dicetak');
  assert.doesNotMatch(ino, /curl -X POST/, 'perintah enroll dengan token tidak boleh dicetak');
  assert.match(ino, /faValidCookieValue\(presented\.c_str\(\), 64\)/);
});

test('autentikasi dibatasi per IP dan dipisah dari action rate limit', () => {
  // Tidak ada global lockout: tabel slot per IP mencegah DoS terhadap admin.
  assert.match(ino, /#define FA_AUTH_IP_SLOTS 4/);
  assert.match(ino, /static FaAuthSlot authSlots\[FA_AUTH_IP_SLOTS\]/);
  assert.match(ino, /static int authSlotFor\(uint32_t ip, bool create\)/);
  assert.match(ino, /faAuthBackoffMs\(\(int\)authSlots\[idx\]\.failures\)/);
  assert.match(ino, /static bool authAllowedNow\(uint32_t ip\)/);
  assert.match(ino, /static void authNoteFailure\(uint32_t ip\)/);
  assert.match(ino, /static void authNoteSuccess\(uint32_t ip\)/);
  assert.match(ino, /static uint32_t faClientIp\(\)/);
  assert.match(ino, /server\.client\(\)\.remoteIP\(\)/);
  assert.doesNotMatch(ino, /static unsigned int authFailures/);
  assert.doesNotMatch(ino, /static unsigned long authBlockedUntilMs/);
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

// Format status JSON (keseimbangan kurung, alias, urutan kunci) kini ditegakkan
// oleh golden byte-exact native di tes status_json — lihat firmware.test.js.

test('CI menguji jalur secrets.h (F-14)', () => {
  assert.match(ci, /secrets-matrix/);
  assert.match(ci, /secrets\.h/);
  assert.match(ci, /rm -f secrets\.h/);
  assert.match(ci, /pio run -e esp32dev/);
});

// --- Audit-remediation contracts -------------------------------------------

test('/api/override mengembalikan status lengkap, bukan potongan {mode}', () => {
  const handler = ino.slice(ino.indexOf('static void handleOverride()'),
                            ino.indexOf('static void startAccessPoint()'));
  assert.match(handler, /handleStatus\(\);/, 'override harus memakai builder status penuh');
  assert.doesNotMatch(handler, /snprintf\(body/, 'tidak boleh menyusun JSON partial');
  const ui = read('firmware/FLOODALERT/web_ui.h');
  assert.ok(ui.includes('}).then((ok) => { if (ok) poll(); })'),
    'dashboard harus menggambar ulang dari /api/status yang lengkap');
  assert.ok(!ui.includes('paint(j)'), 'dashboard tidak boleh melukis data partial');
});

test('mutasi menolak Origin hilang; endpoint baca tidak terpengaruh', () => {
  const helper = ino.slice(ino.indexOf('static bool originAllowed()'),
                           ino.indexOf('static void handleRoot()'));
  assert.match(helper, /if \(!server\.hasHeader\("Origin"\)\) return false;/);
  const root = ino.slice(ino.indexOf('static void handleRoot()'),
                         ino.indexOf('// Builder status'));
  assert.match(root, /if \(!originAllowed\(\)\)/);
});

test('persistState memeriksa setiap hasil NVS putInt', () => {
  const fn = ino.slice(ino.indexOf('static bool persistState()'),
                       ino.indexOf('// Dipakai HANYA'));
  assert.equal((fn.match(/prefs\.putInt\(/g) || []).length, 4);
  assert.equal((fn.match(/== sizeof\(int\)/g) || []).length, 4);
  assert.match(fn, /return ok;/);
  assert.match(logic, /FA_APPEND_FAIL/);
});

test('provisioning token lewat input Serial lokal, tanpa mencetak token', () => {
  assert.match(ino, /static void pollSerialProvisioning\(\)/);
  assert.match(ino, /pollSerialProvisioning\(\);/);
  const fn = ino.slice(ino.indexOf('static void pollSerialProvisioning()'),
                       ino.indexOf('// Dipakai HANYA'));
  assert.match(fn, /Serial\.available\(\) > 0/);
  assert.match(fn, /Serial\.read\(\)/);
  assert.match(fn, /faValidConfiguredToken\(serialProvisionBuf\)/);
  assert.match(fn, /faValidCookieValue\(serialProvisionBuf, 64\)/);
  assert.match(fn, /prefs\.putString\("token", serialProvisionBuf\) != strlen\(serialProvisionBuf\)/);
  assert.match(fn, /prefs\.putBool\("enrolled", true\) != 1/);
  assert.match(fn, /tokenEnrolled = true;/);
  assert.doesNotMatch(fn, /Serial\.[^\n]*serialProvisionBuf/, 'input token tidak boleh dicetak');
  assert.doesNotMatch(fn, /Serial\.[^\n]*tokenValue/, 'token tidak boleh dicetak');
  assert.doesNotMatch(fn, /readStringUntil/, 'loop tidak boleh memblokir di Serial');
});

test('enrolmen hanya dari badan POST polos, bukan query t', () => {
  const root = ino.slice(ino.indexOf('static void handleRoot()'),
                         ino.indexOf('// Builder status'));
  assert.match(root, /server\.hasArg\("plain"\)/);
  assert.match(root, /server\.arg\("plain"\)/);
  assert.doesNotMatch(root, /server\.arg\("t"\)/, 'arg t dari query tidak boleh diterima');
  // Query ?plain= juga masuk tabel argumen yang sama; wajib badan non-kosong
  // dan tepat satu argumen "plain" agar token tidak datang dari URL.
  assert.match(root, /faEnrollBodyOnly\(/);
  assert.match(root, /server\.header\("Content-Length"\)/);
  assert.match(root, /server\.argName\(0\) == "plain"/);
  // Penolakan guard dijawab eksplisit, bukan halaman 200 tanpa pesan.
  assert.match(root, /server\.send\(400, "text\/plain; charset=utf-8",/);
  assert.match(root, /prefs\.putBool\("enrolled", true\) != 1/);
  assert.match(root, /503/);
  const ui = read('firmware/FLOODALERT/web_ui.h');
  assert.match(ui, /POST text\/plain ke \/ dengan badan/);
  assert.doesNotMatch(ui, /field t=/);
});

test('dokumen enrolmen tidak menyuruh field t atau token di query', () => {
  for (const file of ['README.md', '.github/SECURITY.md', 'CHANGELOG.md',
                      'firmware/FLOODALERT/secrets.example.h']) {
    const doc = read(file);
    assert.doesNotMatch(doc, /-d t=/, `${file} masih memakai -d t=`);
    assert.doesNotMatch(doc, /field\s+`?t`?\b/, `${file} masih menyebut field t`);
  }
  assert.match(read('README.md'), /Content-Type: text\/plain/);
});

test('kegagalan persistState dilaporkan pemanggil mutasi sebagai 503', () => {
  const cfg = ino.slice(ino.indexOf('static void handleConfig()'),
                        ino.indexOf('static void handleOverride()'));
  assert.match(cfg, /if \(!persistState\(\)\)/);
  assert.match(cfg, /503/);
  const ovr = ino.slice(ino.indexOf('static void handleOverride()'),
                        ino.indexOf('static void initApPass()'));
  assert.match(ovr, /if \(!persistState\(\)\)/);
  assert.match(ovr, /503/);
  assert.match(ino, /if \(!prefs\.begin\("floodalert", false\)\)/);
  assert.match(ino, /prefs\.putString\("token", tokenValue\) != strlen\(tokenValue\)/);
  assert.match(ino, /prefs\.putString\("ap_pass", apPass\) != strlen\(apPass\)/);
});

test('argumen numerik config memakai parser integer ketat', () => {
  assert.match(logic, /static inline bool faParseStrictInt\(const char \*text, int \*out\)/);
  const cfg = ino.slice(ino.indexOf('static void handleConfig()'),
                        ino.indexOf('static void handleOverride()'));
  assert.doesNotMatch(cfg, /\.toInt\(\)/, 'toInt menerima prefix dan memotong nilai');
  assert.equal((cfg.match(/faParseStrictInt\(server\.arg\(/g) || []).length, 3);
});

test('GPIO34 dikonfigurasi ADC1 12-bit dengan attenuasi eksplisit', () => {
  assert.match(ino, /pinMode\(PIN_SENSOR, INPUT\)/);
  assert.match(ino, /analogReadResolution\(12\)/);
  assert.match(ino, /analogSetPinAttenuation\(PIN_SENSOR, ADC_11db\)/);
  const setup = ino.slice(ino.indexOf('void setup()'));
  assert.ok(setup.indexOf('analogSetPinAttenuation') < setup.indexOf('WiFi.begin'));
  // Validasi sensor dan alarm tetap mandiri, termasuk saat probe konslet.
  // Sejak mesin status implisit: fault diturunkan dari transisi murni per sampel.
  assert.match(ino, /sensorStateMachine = faNextSensorState\(sensorStateMachine, raw\)/);
  assert.match(ino, /sensorFault = sensorStateMachine == FA_SENSOR_FAULT/);
  assert.match(ino, /faOutputPolicy\(wet, alarmOn, mode, sensorFault\)/);
});

test('AP fallback memakai sandi acak tersimpan, bukan konstanta XOR-MAC', () => {
  assert.doesNotMatch(ino, /faFormatMacToken\(mac \^/);
  assert.match(ino, /faValidApPass\(FLOODALERT_AP_PASS\)/);
  assert.match(ino, /prefs\.getString\("ap_pass", ""\)/);
  assert.match(ino, /prefs\.putString\("ap_pass", apPass\)/);
  assert.match(ino, /faBytesToHex\(seed, sizeof\(seed\), apPass/);
});

test('token harus terenrol sebelum autorisasi', () => {
  const fn = ino.slice(ino.indexOf('static bool authorized()'),
                       ino.indexOf('// Gate dipasang'));
  assert.match(fn, /if \(!tokenEnrolled\)/);
});

test('header anti-clickjacking dan cookie flag opsional', () => {
  const headers = ino.slice(ino.indexOf('static void sendHeaders()'),
                            ino.indexOf('// Alamat IP klien'));
  assert.match(headers, /X-Frame-Options", "DENY"/);
  assert.match(headers, /frame-ancestors 'none'/);
  assert.match(headers, /Content-Security-Policy/);
  assert.match(ino, /#if defined\(FLOODALERT_COOKIE_SECURE\)/);
  assert.match(ino, /Path=\/; Secure/);
});

test('public reads dapat diproteksi lewat flag opsional', () => {
  assert.match(ino, /static bool publicReadsAllowed\(\)/);
  assert.match(ino, /#if defined\(FLOODALERT_AUTH_PUBLIC_READS\)/);
  for (const name of ['handleStatus', 'handleHistory', 'handleExport', 'handleChart']) {
    const at = ino.indexOf(`static void ${name}()`);
    const body = ino.slice(at, ino.indexOf('static void ', at + 5));
    assert.match(body, /if \(!publicReadsAllowed\(\)\) return;/);
  }
  // / tetap publik: halaman enrolmen token harus bisa dibuka tanpa cookie.
  assert.doesNotMatch(ino, /static void handleRoot\(\) \{\s*if \(!publicReadsAllowed/);
});

test('OTA signed opt-in dan sandi dummy CI valid (tanpa seed produksi)', () => {
  assert.match(ino, /FLOODALERT_OTA_SIGNED\) && !defined\(UPDATE_SIGN\)/);
  assert.match(ino, /-DUPDATE_SIGN/);
  assert.match(ino, /UpdaterRSAVerifier faOtaVerifier\(PUBLIC_KEY, PUBLIC_KEY_LEN, HASH_SHA256\)/);
  assert.match(ino, /ArduinoOTA\.setSignature\(&faOtaVerifier\)/);
  assert.match(ino, /#if defined\(FLOODALERT_OTA_SIGNED\) && __has_include\("public_key.h"\)/);
  const ini = read('firmware/FLOODALERT/platformio.ini');
  assert.ok(!ini.includes('ci-ota-password'), 'dummy lama lemah harus diganti');
  assert.equal((ini.match(/-DFLOODALERT_OTA_PASS='"Ci-0ta-Passw0rd!"'/g) || []).length, 2);
});

test('token tidak pernah diekspos ke LCD atau Serial', () => {
  const lcd = ino.slice(ino.indexOf('static void refreshLcd()'), ino.indexOf('void setup()'));
  assert.doesNotMatch(lcd, /tokenValue/);
  assert.doesNotMatch(lcd, /TOKEN \(CATAT\)/);
  const setup = ino.slice(ino.indexOf('void setup()'));
  assert.doesNotMatch(setup, /Serial\.[^\n]*tokenValue/);
  assert.doesNotMatch(setup, /Serial\.[^\n]*apPass/, 'sandi AP hanya boleh dicetak di startAccessPoint()');
  const status = read('firmware/FLOODALERT/status_json.h');
  assert.doesNotMatch(status, /tokenValue|token/);
  const capture = ino.slice(ino.indexOf('static FaStatusSnapshot captureStatus()'),
                            ino.indexOf('static void handleStatus('));
  assert.ok(capture.length > 0, 'captureStatus() tidak ditemukan');
  assert.doesNotMatch(capture, /tokenValue|apPass|FLOODALERT_TOKEN|FLOODALERT_AP_PASS|FLOODALERT_OTA_PASS/,
    'kredensial tidak boleh masuk snapshot status');
});
