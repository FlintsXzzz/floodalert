// Guard struktur proposal FLOODALERT (mirror dari job proposal-guard CI).
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const proposal = fs.readFileSync(
  path.resolve(__dirname, '..', '..', 'proposal_FLOODALERT_Kelompok_2.md'), 'utf8');

test('BAB I sampai V hadir', () => {
  for (const roman of ['I', 'II', 'III', 'IV', 'V']) {
    assert.match(proposal, new RegExp(`^\\*\\*BAB ${roman}\\s*$`, 'm'));
  }
});

test('placeholder sengaja dikosongkan', () => {
  assert.match(proposal, /\\\[TEMPAT LOGO RESMI SEKOLAH\\\]/);
  assert.match(proposal, /\[Isi\]/);
});

test('RAB dan baris INA219 sesuai', () => {
  assert.match(proposal, /Rp193\.000/);
  assert.match(proposal, /Rp228\.000/);
  assert.match(proposal, /INA219/);
});

test('proposal bersih dari artefak konversi', () => {
  assert.doesNotMatch(proposal, /†L/);
  assert.doesNotMatch(proposal, /[\u4e00-\u9fff\u3040-\u30ff]/);
  const tooLong = proposal.split(/\r?\n/).findIndex((line) => line.length > 10000);
  assert.equal(tooLong, -1, `Baris ${tooLong + 1} melebihi 10000 karakter`);
});
