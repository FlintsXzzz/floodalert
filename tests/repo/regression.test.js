// Statische regressietests (tanpa HTTP-integratietests).
// Tes ini memeriksa kontrak teks sumber; perilaku pure helper ada di tests/native.
'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.join(__dirname, '..', '..');
const ino = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'FLOODALERT.ino'), 'utf8');
const webui = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'web_ui.h'), 'utf8');
const logic = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'logic.h'), 'utf8');
const nativeTest = fs.readFileSync(path.join(root, 'tests', 'native', 'test', 'test_logic', 'test_logic.cpp'), 'utf8');
const readme = fs.readFileSync(path.join(root, 'README.md'), 'utf8');
const security = fs.readFileSync(path.join(root, '.github', 'SECURITY.md'), 'utf8');

function section(source, start, end) {
  const a = source.indexOf(start);
  const b = end ? source.indexOf(end, a) : source.length;
  assert.ok(a >= 0, `marker tidak ditemukan: ${start}`);
  assert.ok(b > a, `eindmarker tidak ditemukan: ${end}`);
  return source.slice(a, b);
}

test('collectHeaders harus berada sebelum server.begin()', () => {
  const collect = ino.indexOf('collectHeaders');
  const begin = ino.indexOf('server.begin();');
  assert.ok(collect >= 0, 'collectHeaders tidak ditemukan');
  assert.ok(begin >= 0, 'server.begin() tidak ditemukan');
  assert.ok(collect < begin, 'collectHeaders harus sebelum server.begin()');
});

test('Cookie, Origin dan Host harus terdaftar', () => {
  assert.match(ino, /const char \*collectHeaders\[\] = \{"Cookie", "Origin", "Host"\};/);
  assert.match(ino, /server\.collectHeaders\(collectHeaders, 3\);/);
});

test('tidak boleh ada zwang origin.endsWith(host)', () => {
  assert.ok(!ino.includes('origin.endsWith(host)'), 'zwang suffix-kontrol origin tidak boleh ada');
});

test('originAllowed-helper harus dipakai oleh ketiga route', () => {
  assert.ok(ino.includes('static bool originAllowed()'), 'helper tidak ditemukan');
  const calls = (ino.match(/!originAllowed\(\)/g) || []).length;
  assert.equal(calls, 3, 'handleRoot, handleConfig dan handleOverride harus memakai originAllowed()');
});

test('handleRoot menolak origin tidak valid dengan 403', () => {
  const rootHandler = section(ino, 'static void handleRoot()', 'static void handleStatus()');
  assert.match(rootHandler, /if \(!originAllowed\(\)\)/);
  assert.match(rootHandler, /server\.send\(403, "text\/plain; charset=utf-8", "Origin ditolak"\)/);
});

test('handleConfig mewajibkan POST untuk perubahan state', () => {
  const handler = section(ino, 'static void handleConfig()', 'static void handleOverride()');
  assert.match(handler, /server\.method\(\) != HTTP_POST/);
  assert.match(handler, /server\.send\(405, "text\/plain; charset=utf-8", "Metode harus POST"\)/);
  assert.ok(handler.indexOf('HTTP_POST') < handler.indexOf('!authorized() || !actionAllowed()'),
    'kontrol metode harus sebelum gerbang laju');
});

test('handleOverride mewajibkan POST dan menolak GET', () => {
  const handler = section(ino, 'static void handleOverride()', 'static void startAccessPoint()');
  assert.match(handler, /server\.method\(\) != HTTP_POST/);
  assert.match(handler, /server\.send\(405, "text\/plain; charset=utf-8", "Metode harus POST"\)/);
  assert.ok(handler.indexOf('HTTP_POST') < handler.indexOf('!authorized() || !actionAllowed()'),
    'kontrol metode harus sebelum gerbang laju');
});

test('dashboard JS memakai POST untuk override', () => {
  assert.ok(webui.includes("fetch('/api/override', {method: 'POST'"), 'override harus POST');
  assert.ok(webui.includes("body: 'mode=' + encodeURIComponent(mode)"), 'override-body tidak ditemukan');
  assert.ok(!webui.includes("fetch('/api/override?mode='"), 'GET dengan queryparam tidak diizinkan');
});

test('origin helper harus tepat dan hanya diuji di lapisan murni', () => {
  assert.match(logic, /bool faOriginAllowed\(const char \*origin, const char \*host\)/);
  assert.ok(nativeTest.includes('RUN_TEST(test_fa_origin_allowed);'), 'native origin-test tidak ditemukan');
});

test('geometri LCD 20x4', () => {
  assert.ok(ino.includes('static const int LCD_COLUMNS = 20;'));
  assert.ok(ino.includes('static const int LCD_ROWS = 4;'));
  assert.ok(ino.includes('LiquidCrystal_I2C(lcdAddr, LCD_COLUMNS, LCD_ROWS)'));
});

test('refreshLcd menulis empat baris terpadu', () => {
  const lcd = section(ino, 'static void refreshLcd()', 'void setup()');
  assert.ok(lcd.includes('char line[LCD_COLUMNS + 1];'));
  assert.ok(lcd.includes('char text[LCD_COLUMNS + 1];'));
  for (const row of ['0, 0', '0, 1', '0, 2', '0, 3']) {
    assert.ok(lcd.includes(`setCursor(${row})`), `baris ${row} tidak ditemukan`);
  }
  assert.equal((lcd.match(/faPadRow\(/g) || []).length, 4, 'semua empat baris harus dipadukan');
  assert.ok(lcd.includes('MODE:%s'), 'baris keempat harus menampilkan mode aktif');
});

test('LED hijau awalnya mati', () => {
  assert.ok(ino.includes('static bool greenOn = false;'), 'greenOn harus false pada awal');
  assert.ok(ino.includes('digitalWrite(PIN_LED_GREEN, LOW);'), 'LED hijau harus LOW pada setup');
});

test('tidak ada sisa pengukuran daya dari firmware', () => {
  // Riwayat sensor dan status tidak boleh menyimpan nilai daya/energi INA219.
  assert.ok(!ino.includes('milliWatt'));
  assert.ok(!ino.includes('energyWh'));
});

test('dashboard dan grafik tidak memuat telemetri INA219', () => {
  // INA219 sudah dihapus: tidak boleh ada sisa bidang atau label daya/energi.
  assert.ok(!/INA219|p_mw|e_wh/.test(webui), 'web_ui tidak boleh menyebut INA219/p_mw/e_wh');
  assert.ok(webui.includes('row(x.t, x.raw, x.v, x.wet)'), 'grafik harus memakai kolom sensor');
  assert.ok(webui.includes('<th>ADC</th><th>Tegangan (V)</th>'), 'tabel wajib punya kolom sensor');
  assert.ok(webui.includes('colspan="4"'), 'empat kolom tabel harus konsisten');
});

test('riwayat dan CSV memakai sensor tanpa sentinel INA219', () => {
  assert.ok(!ino.includes('hist[histHead].mw'), 'riwayat lama (mw) harus dihapus');
  assert.ok(!ino.includes('inaOk'), 'INA219 tidak boleh ada di runtime firmware');
});

test('riwayat dan CSV memakai streaming tanpa buffer statis', () => {
  const history = section(ino, 'static void handleHistory()', 'static void handleChart()');
  assert.ok(history.includes('server.setContentLength(CONTENT_LENGTH_UNKNOWN)'));
  assert.ok(history.includes('server.send(200, "application/json", "")'));
  assert.ok(history.includes('server.sendContent("[")'));
  assert.ok(history.includes('server.sendContent("]")'));
  assert.ok(!history.includes('static char body[4096]'));
  assert.ok(!history.includes('faAppendf'));
  const exp = section(ino, 'static void handleExport()', 'static void handleChart()');
  assert.ok(exp.includes('server.setContentLength(CONTENT_LENGTH_UNKNOWN)'));
  assert.ok(exp.includes('server.send(200, "text/csv; charset=utf-8", "")'));
  assert.ok(exp.includes('server.sendContent("t,raw,v,wet\\n")'));
  assert.ok(!exp.includes('static char body[4096]'));
});

test('documentasi menjelaskan semantik -1', () => {
  assert.match(readme, /-1/);
  assert.match(security, /-1/);
});
