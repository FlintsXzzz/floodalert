// Tes regresi statis (tanpa uji integrasi HTTP).
// Tes ini memeriksa kontrak teks sumber; perilaku pure helper ada di tests/native.
'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');

const root = path.join(__dirname, '..', '..');
const ino = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'FLOODALERT.ino'), 'utf8');
const webui = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'web_ui.h'), 'utf8');
const logic = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'logic.h'), 'utf8');
const nativeTest = fs.readFileSync(path.join(root, 'tests', 'native', 'test', 'test_logic', 'test_logic.cpp'), 'utf8');
// README dipakai tes penjaga endpoint + hitungan tes di bawah (M-12).
const readme = fs.readFileSync(path.join(root, 'README.md'), 'utf8');
fs.readFileSync(path.join(root, '.github', 'SECURITY.md'), 'utf8');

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

test('Cookie, Origin, Host dan Content-Length harus terdaftar', () => {
  assert.match(ino, /const char \*collectHeaders\[\] = \{"Cookie", "Origin", "Host", "Content-Length"\};/);
  assert.match(ino, /server\.collectHeaders\(collectHeaders, 4\);/);
});

test('tidak boleh ada zwang origin.endsWith(host)', () => {
  assert.ok(!ino.includes('origin.endsWith(host)'), 'zwang suffix-kontrol origin tidak boleh ada');
});

test('originAllowed-helper harus dipakai oleh ketiga route', () => {
  assert.ok(ino.includes('static bool originAllowed()'), 'helper tidak ditemukan');
  // Per-handler, bukan hitungan global: refactor teks tidak mematahkannya
  // selama setiap route tetap memanggil helper.
  for (const [name, start, end] of [
    ['handleRoot', 'static void handleRoot()', 'static void handleStatus()'],
    ['handleConfig', 'static void handleConfig()', 'static void handleOverride()'],
    ['handleOverride', 'static void handleOverride()', 'static void initApPass()'],
  ]) {
    const expected = name === 'handleRoot'
      ? /if \(!originAllowed\(\)\)/
      : /if \(!postFromSameOrigin\(\)\) return;/;
    assert.match(section(ino, start, end), expected,
                 `${name} harus memakai ${name === 'handleRoot' ? 'originAllowed' : 'postFromSameOrigin'}()`);
  }
});

test('handleRoot menolak origin tidak valid dengan 403', () => {
  const rootHandler = section(ino, 'static void handleRoot()', 'static void handleStatus()');
  assert.match(rootHandler, /if \(!originAllowed\(\)\)/);
  assert.match(rootHandler, /deny\(403, "Origin ditolak"\)/);
});

test('handleConfig mewajibkan POST untuk perubahan state', () => {
  const handler = section(ino, 'static void handleConfig()', 'static void handleOverride()');
  assert.match(handler, /if \(!postFromSameOrigin\(\)\) return;/);
  const gate = section(ino, 'static bool postFromSameOrigin()', 'static void handleRoot()');
  assert.match(gate, /server\.method\(\) != HTTP_POST/);
  assert.match(gate, /deny\(405, "Metode harus POST"\)/);
  assert.ok(handler.indexOf('postFromSameOrigin') < handler.indexOf('!authorized() || !actionAllowed()'),
    'kontrol metode harus sebelum gerbang laju');
});

test('handleOverride mewajibkan POST dan menolak GET', () => {
  const handler = section(ino, 'static void handleOverride()', 'static void startAccessPoint()');
  assert.match(handler, /if \(!postFromSameOrigin\(\)\) return;/);
  assert.ok(handler.indexOf('postFromSameOrigin') < handler.indexOf('!authorized() || !actionAllowed()'),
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
  assert.ok(lcd.includes('char text[LCD_COLUMNS + 1];'));
  const lcdRowHelper = section(ino, 'static void lcdRow(', 'static void refreshLcd()');
  assert.ok(lcdRowHelper.includes('faPadRow(text, line, sizeof(line), LCD_COLUMNS);'));
  assert.ok(lcdRowHelper.includes('lcd->setCursor(0, row);'));
  for (let row = 0; row < 4; row++) {
    assert.ok(lcd.includes(`lcdRow(${row}, src[${row}]);`), `baris ${row} tidak lewat lcdRow`);
  }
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

test('dokumen antarmuka LCD memuat state machine dan durasi target', () => {
  const ui = fs.readFileSync(path.join(root, 'docs', 'lcd-ascii-ui.md'), 'utf8');
  assert.match(ui, /FA_LCD_SPLASH/);
  assert.match(ui, /FA_LCD_SENSOR_FAULT/);
  assert.match(ui, /faLcdChooseState/);
  assert.match(ui, /120[–-]250 ms/);
});

// --- LCD ASCII UI (Phase B) ------------------------------------------------

test('LCD UI memakai state machine murni, bukan delay', () => {
  assert.match(logic, /enum FaLcdState \{/);
  assert.match(logic, /FA_LCD_SPLASH/);
  assert.match(logic, /FA_LCD_SENSOR_FAULT/);
  assert.match(logic, /faLcdChooseState\(bool alarm, bool fault, bool samplesSeen/);
  assert.ok(ino.includes('faLcdChooseState(alarmOn, sensorFault'),
    'refreshLcd harus memakai state machine');
  assert.ok(ino.includes('typedef FaLcdState LcdUiState;'));
  // State maju walau LCD tidak terpasang; guard tidak boleh mendahuluinya.
  const lcdFn = section(ino, 'static void refreshLcd()', 'void setup()');
  assert.ok(lcdFn.indexOf('lcdState = faLcdChooseState') <
                lcdFn.indexOf('if (!lcdOk || !lcd) return;'),
            'state LCD harus dipilih sebelum guard LCD');
});

test('web_ui.h hanya menulis teks, tanpa sink HTML mentah', () => {
  // CSP halaman masih mengizinkan script inline, jadi injeksi harus dicegah
  // di sumber: UI bawaan firmware hanya boleh memakai textContent.
  for (const sink of ['innerHTML', 'outerHTML', 'insertAdjacentHTML', 'document.write']) {
    const re = new RegExp(`\\b${sink.replace('.', '\\.')}\\b`);
    assert.doesNotMatch(webui, re, `web_ui.h tidak boleh memakai ${sink}`);
  }
  assert.match(webui, /\.textContent\s*=/, 'UI harus menulis lewat textContent');
});

test('baris function di HTML/JS diindentasi satu spasi untuk ino2cpp', () => {
  const lines = webui.split(/\r?\n/).filter((line) => /^\s*function\b/.test(line));
  assert.ok(lines.length >= 6, 'baris function di web_ui.h tidak ditemukan');
  for (const line of lines) {
    assert.match(line, /^ function\b/,
                 `baris function harus tepat satu spasi: ${line.trim()}`);
  }
});

test('OTA memakai port 8266 dan host floodalert.local', () => {
  assert.match(ino, /ArduinoOTA\.setPort\(8266\)/);
  assert.match(ino, /ArduinoOTA\.setHostname\("floodalert"\)/);
});

test('paket LCD arduino-cli dan PlatformIO tetap berbeda dan terkunci', () => {
  const pio = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'platformio.ini'), 'utf8');
  const ci = fs.readFileSync(path.join(root, '.github', 'workflows', 'ci.yml'), 'utf8');
  assert.match(pio, /LiquidCrystal_I2C@1\.1\.4/);
  assert.match(ci, /LiquidCrystal I2C@1\.1\.2/);
});

test('splash dan spinner memakai durasi target', () => {
  const splash = Number((logic.match(/FA_LCD_SPLASH_MS = (\d+)UL/) || [])[1]);
  assert.ok(splash >= 1500 && splash <= 2000, `splash ${splash} ms di luar 1500-2000`);
  const spin = Number((logic.match(/FA_LCD_SPINNER_MS = (\d+)UL/) || [])[1]);
  assert.ok(spin >= 120 && spin <= 250, `spinner ${spin} ms di luar 120-250`);
  assert.ok(ino.includes('LCD_ANIM_MS'), 'loop harus mempercepat redraw saat animasi');
  // READY hanya 600 ms; kadens 150 ms harus mencakupnya lewat helper murni.
  assert.match(ino, /faLcdAnimating\(lcdState\)/);
  assert.match(logic, /static inline bool faLcdAnimating\(FaLcdState state\)/);
});

test('alarm mendahului splash dan boot', () => {
  const fn = section(logic, 'static inline FaLcdState faLcdChooseState', '// Nama layar');
  const alarmAt = fn.indexOf('if (alarm) return FA_LCD_ALARM;');
  assert.ok(alarmAt >= 0, 'cabang alarm tidak ditemukan');
  assert.ok(alarmAt < fn.indexOf('return FA_LCD_SPLASH;'), 'alarm harus sebelum splash');
  assert.ok(alarmAt < fn.indexOf('return FA_LCD_BOOT;'), 'alarm harus sebelum boot');
});

test('sensor fault mendahului layar info dekoratif', () => {
  const fn = section(logic, 'static inline FaLcdState faLcdChooseState', '// Nama layar');
  const fault = fn.indexOf('return FA_LCD_SENSOR_FAULT;');
  assert.ok(fault > 0, 'cabang fault tidak ditemukan');
  assert.ok(fault < fn.indexOf('return FA_LCD_DIAGNOSTIC;'));
  assert.ok(fault < fn.indexOf('return FA_LCD_READY;'));
});

test('LCD tidak pernah memutuskan alarm atau menggerakkan GPIO', () => {
  const fn = section(ino, 'static void refreshLcd()', 'void setup()');
  assert.ok(!/faOutputPolicy|faWetDecision|digitalWrite\(/.test(fn),
    'lapisan tampilan tidak boleh menyentuh keputusan alarm/aktuator');
});

test('teks layar LCD murni ASCII', () => {
  const fn = section(ino, 'static void refreshLcd()', 'void setup()');
  const literals = fn.match(/"[^"\n]*"/g) || [];
  assert.ok(literals.length >= 8, 'literal layar tidak ditemukan');
  for (const lit of literals) {
    const body = lit.slice(1, -1);
    assert.ok(/^[\x20-\x7E]*$/.test(body), `literal non-ASCII: ${lit}`);
  }
});

// --- Boot experience: lima layar + varian seni ASCII ----------------------

test('boot LCD memuat lima layar startup yang diminta', () => {
  for (const label of [
    'SYSTEM START', 'faLcdArtRow(FA_ART_WORDMARK', 'INITIALIZING...',
    'HARDWARE CHECK', 'ESP32       : OK', 'LCD 2004    : %s',
    'SENSOR      : CHECK', 'FLOODALERT ONLINE', 'SYSTEM READY',
    'MONITORING WATER', 'STATUS: STANDBY',
  ]) {
    assert.ok(ino.includes(label), `layar boot kehilangan label: ${label}`);
  }
});

test('bilah progres hanya memakai langkah inisialisasi nyata', () => {
  assert.match(logic, /faLcdProgressBar\(char \*dst, size_t size, unsigned int done\)/);
  for (const step of [
    'netState != NET_CONNECTING', 'bootPhase >= BOOT_I2C',
    'i2cDevices > 0', 'bootPhase == BOOT_READY',
  ]) {
    assert.ok(ino.includes(step), `langkah nyata tidak dipakai: ${step}`);
  }
  assert.ok(ino.includes('faLcdProgressBar(bar, sizeof(bar), done)'),
    'bilah progres tidak diberi jumlah langkah nyata');
});

test('hardware check tidak mengarang hasil validasi sensor', () => {
  assert.ok(ino.includes('lcdOk ? "OK" : "NO"'), 'status LCD harus dari hasil deteksi nyata');
  assert.ok(ino.includes('"SENSOR      : CHECK"'), 'sensor harus ditandai CHECK, bukan OK');
  assert.ok(!ino.includes('"SENSOR      : OK"'), 'jangan mengklaim sensor tervalidasi');
});

test('durasi animasi dapat dilewati atau dipersingkat', () => {
  assert.ok(ino.includes('FLOODALERT_BOOT_SKIP'));
  assert.ok(ino.includes('FLOODALERT_BOOT_FAST'));
  const fn = section(ino, 'static unsigned long faLcdElapsedMs()', '// Menyusun satu layar');
  assert.ok(fn.includes('0xFFFFFFFFUL'), 'skip harus masuk ke layar runtime');
  assert.ok(fn.includes('* 8UL'), 'fast harus mempercepat animasi');
});

test('perpustakaan seni ASCII mencakup delapan varian 20x4', () => {
  for (const name of [
    'FA_ART_WORDMARK', 'FA_ART_WAVE', 'FA_ART_RADAR', 'FA_ART_LOADING',
    'FA_ART_SENSOR', 'FA_ART_WARNING', 'FA_ART_FAULT', 'FA_ART_EMERGENCY',
  ]) {
    assert.match(logic, new RegExp(name));
  }
  assert.match(logic, /enum FaLcdArt \{/);
});

test('README mendokumentasikan endpoint tulis POST-only (M-12a)', () => {
  assert.ok(!/`GET \/api\/override\?mode/.test(readme),
    'README masih mendokumentasikan GET /api/override; firmware hanya menerima POST (405)');
  assert.match(readme, /`POST \/api\/override\?mode=/);
  assert.match(readme, /POST-only/);
});

test('README menyebut hitungan tes yang sesuai aktual (M-12b)', () => {
  // Hanya berkas tracked: hitungan README harus lolos pada checkout bersih,
  // bukan tertopang berkas untracked lokal di working tree.
  const repoCount = execFileSync('git', ['ls-files', 'tests/repo'], { cwd: root, encoding: 'utf8' })
    .split('\n')
    .filter((name) => name.endsWith('.test.js'))
    .reduce((total, name) => {
      const src = fs.readFileSync(path.join(root, name), 'utf8');
      return total + (src.match(/^test\(/gm) || []).length;
    }, 0);
  const nativeRoot = path.join(root, 'tests', 'native', 'test');
  const nativeCount = fs.readdirSync(nativeRoot, { withFileTypes: true })
    .filter((entry) => entry.isDirectory())
    .reduce((total, entry) => {
      const file = path.join(nativeRoot, entry.name, `${entry.name}.cpp`);
      if (!fs.existsSync(file)) return total;
      const src = fs.readFileSync(file, 'utf8');
      return total + (src.match(/RUN_TEST\(/g) || []).length;
    }, 0);
  const statedNative = Number(readme.match(/(\d+) tes Unity/)[1]);
  const statedRepo = Number(readme.match(/(\d+) tes Node/)[1]);
  assert.equal(statedNative, nativeCount,
    `README menyebut ${statedNative} tes Unity, aktual ${nativeCount} RUN_TEST`);
  assert.equal(statedRepo, repoCount,
    `README menyebut ${statedRepo} tes Node, aktual ${repoCount} test()`);
});

test('hygiene memindai .github/CODEOWNERS (M-14)', () => {
  const hygiene = fs.readFileSync(path.join(root, 'tests', 'repo', 'hygiene.test.js'), 'utf8');
  assert.match(hygiene, /CODEOWNERS/);
});

test('CI tidak lagi memasang pustaka INA219', () => {
  const ci = fs.readFileSync(path.join(root, '.github', 'workflows', 'ci.yml'), 'utf8');
  assert.ok(!/Adafruit INA219@/.test(ci), 'INA219 masih dipasang oleh CI');
  assert.ok(ci.includes('INA219 masih disebut di proposal'),
    'guard proposal terhadap INA219 harus tetap ada');
});
