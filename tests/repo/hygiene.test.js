// Menolak peninggalan SMARTLUX di berkas yang dimiliki FLOODALERT.
// docs/superpowers (desain/rencana), .github selain CODEOWNERS (riwayat),
// CHANGELOG (riwayat), dan tests/repo (guard yang memang menyebut token
// terlarang) tidak dipindai. CODEOWNERS tetap dipindai (M-14).
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..', '..');
const read = (rel) => fs.readFileSync(path.join(root, rel), 'utf8');

const SKIP_DIRS = new Set(['.git', '.pio', '.superpowers', 'node_modules', 'superpowers', '.github', '.ruff_cache', '.opencode']);
const SKIP_FILES = new Set(['CHANGELOG.md']);
const TEXT_EXT = new Set(['.md', '.ino', '.h', '.hpp', '.cpp', '.ini', '.js', '.yml', '.yaml', '.csv', '.scad', '.txt', '.example']);
const ALLOWED_EXTLESS = new Set(['.gitignore', 'LICENSE', 'CODEOWNERS']);
const LEGACY = /\b(?:LDR|PIR|MOSFET|OLED|BH1750)\b|SLX_|smartlux/gi;

function* sourceFiles(dir = root) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.name === '.github' && entry.isDirectory()) {
      const codeowners = path.join(full, 'CODEOWNERS');
      if (fs.existsSync(codeowners)) yield codeowners;
      continue;
    }
    if (SKIP_DIRS.has(entry.name)) continue;
    if (entry.isDirectory()) {
      if (full === path.join(root, 'tests', 'repo')) continue;
      yield* sourceFiles(full);
    } else if (entry.isFile() && !SKIP_FILES.has(entry.name) &&
               (TEXT_EXT.has(path.extname(entry.name)) || ALLOWED_EXTLESS.has(entry.name))) {
      yield full;
    }
  }
}

test('tidak ada peninggalan SMARTLUX di berkas FLOODALERT', () => {
  const offenders = [];
  for (const file of sourceFiles()) {
    const rel = path.relative(root, file);
    fs.readFileSync(file, 'utf8').split(/\r?\n/).forEach((line, i) => {
      LEGACY.lastIndex = 0;
      if (LEGACY.test(line)) offenders.push(`${rel}:${i + 1}`);
      if (/batasAir\s*=\s*1500/.test(line) &&
          !/bukan nilai final|bukan dari contoh/.test(line)) {
        offenders.push(`${rel}:${i + 1} (batasAir = 1500)`);
      }
    });
  }
  assert.deepEqual(offenders, [], `Peninggalan ditemukan: ${offenders.join(', ')}`);
});

test('.gitignore menutup artefak dan rahasia yang dilarang', () => {
  const ignore = read('.gitignore');
  for (const entry of ['firmware/FLOODALERT/secrets.h',
                       'firmware/FLOODALERT/public_key.h',
                       '.pio/', '.slim/', '*.stl']) {
    assert.ok(ignore.includes(entry), `.gitignore harus memuat ${entry}`);
  }
});

test('AGENTS.md memuat gate hardware yang mengikat', () => {
  const agents = read('AGENTS.md');
  assert.match(agents, /foto bagian belakang LCD/i);
  assert.match(agents, /3,6 V/);
  assert.match(agents, /satu sumber 5 V/i);
  assert.match(agents, /\/build-floodalert/);
});

test('QUALITY-BAR.md memuat enam perintah verifikasi', () => {
  const bar = read('docs/QUALITY-BAR.md');
  for (const command of [
    'proposal-guard',
    'arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT',
    'pio run -d firmware/FLOODALERT -e <env>',
    'pio test -d tests/native -e native',
    'node --test tests/repo/*.test.js',
    'Hardware Gates',
  ]) {
    assert.ok(bar.includes(command), `Perintah verifikasi hilang: ${command}`);
  }
});

test('dokumen mengikuti kontrak status 20 kunci dan MQTT 7 entitas', () => {
  const agents = read('AGENTS.md');
  assert.match(agents, /20 kunci/, 'AGENTS.md harus menyebut 20 kunci status');
  assert.match(agents, /7 entitas/, 'AGENTS.md harus menyebut 7 entitas MQTT');
  for (const key of ['sensor_on', 'sensor_off', 'delay_s', 'mode']) {
    assert.ok(agents.includes(key), `AGENTS.md harus menyebut kunci NVS ${key}`);
  }
  const bar = read('docs/QUALITY-BAR.md');
  assert.match(bar, /20 kunci/, 'QUALITY-BAR.md harus menyebut 20 kunci status');
  assert.match(bar, /7 entitas/, 'QUALITY-BAR.md harus menyebut 7 entitas MQTT');
  assert.match(bar, /t,raw,v,wet/, 'QUALITY-BAR.md harus mendokumentasikan kolom riwayat');
});
