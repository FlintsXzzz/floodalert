// Statische regressietests (GEEN HTTP-integratietests).
// Deze tests controleren broncodecontracten; runtime-gedrag van pure helpers
// wordt door tests/native (Unity) en door echte HTTP-integratietests getest.
'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const root = path.join(__dirname, '..', '..');
const ino = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'FLOODALERT.ino'), 'utf8');
const logic = fs.readFileSync(path.join(root, 'firmware', 'FLOODALERT', 'logic.h'), 'utf8');
const nativeTest = fs.readFileSync(path.join(root, 'tests', 'native', 'test', 'test_logic', 'test_logic.cpp'), 'utf8');
const readme = fs.readFileSync(path.join(root, 'README.md'), 'utf8');
const security = fs.readFileSync(path.join(root, '.github', 'SECURITY.md'), 'utf8');

function section(source, start, end) {
  const a = source.indexOf(start);
  const b = end ? source.indexOf(end, a) : source.length;
  assert.ok(a >= 0, `marker niet gevonden: ${start}`);
  assert.ok(b > a, `eindmarker niet gevonden: ${end}`);
  return source.slice(a, b);
}

test('collectHeaders staat vr server.begin()', () => {
  const collect = ino.indexOf('collectHeaders');
  const begin = ino.indexOf('server.begin();');
  assert.ok(collect >= 0, 'collectHeaders ontbreekt');
  assert.ok(begin >= 0, 'server.begin() ontbreekt');
  assert.ok(collect < begin, 'collectHeaders moet vr server.begin() staan');
});

test('Cookie, Origin en Host worden geregistreerd', () => {
  assert.match(ino, /const char \*collectHeaders\[\] = \{"Cookie", "Origin", "Host"\};/);
  assert.match(ino, /server\.collectHeaders\(collectHeaders, 3\);/);
});

test('geen zwakke origin.endsWith(host)-controle', () => {
  assert.ok(!ino.includes('origin.endsWith(host)'), 'zwakke suffixcontrole mag niet terugkomen');
});

test('originAllowed-helper wordt door alle drie de routes gebruikt', () => {
  assert.ok(ino.includes('static bool originAllowed()'), 'helper ontbreekt');
  const calls = (ino.match(/!originAllowed\(\)/g) || []).length;
  assert.equal(calls, 3, 'handleRoot, handleConfig en handleOverride moeten originAllowed() aanroepen');
});

test('handleRoot weigert ongeldige origin met 403', () => {
  const rootHandler = section(ino, 'static void handleRoot()', 'static void handleStatus()');
  assert.match(rootHandler, /if \(!originAllowed\(\)\)/);
  assert.match(rootHandler, /server\.send\(403, "text\/plain; charset=utf-8", "Origin ditolak"\)/);
});

test('handleConfig eist POST voor state changes', () => {
  const handler = section(ino, 'static void handleConfig()', 'static void handleOverride()');
  assert.match(handler, /server\.method\(\) != HTTP_POST/);
  assert.match(handler, /server\.send\(405, "text\/plain; charset=utf-8", "Metode harus POST"\)/);
  assert.ok(handler.indexOf('HTTP_POST') < handler.indexOf('!authorized() || !actionAllowed()'),
    'methodecontrole moet vr rate limiting staan');
});

test('handleOverride eist POST en weigert GET', () => {
  const handler = section(ino, 'static void handleOverride()', 'static void startAccessPoint()');
  assert.match(handler, /server\.method\(\) != HTTP_POST/);
  assert.match(handler, /server\.send\(405, "text\/plain; charset=utf-8", "Metode harus POST"\)/);
  assert.ok(handler.indexOf('HTTP_POST') < handler.indexOf('!authorized() || !actionAllowed()'),
    'methodecontrole moet vr rate limiting staan');
});

test('dashboard JS gebruikt POST voor override', () => {
  assert.ok(ino.includes("fetch('/api/override', {method: 'POST'"), 'override moet POST zijn');
  assert.ok(ino.includes("body: 'mode=' + encodeURIComponent(mode)"), 'override-body ontbreekt');
  assert.ok(!ino.includes("fetch('/api/override?mode='"), 'GET met queryparam is niet toegestaan');
});

test('exacte origin-helper bestaat en is puur getest', () => {
  assert.match(logic, /bool faOriginAllowed\(const char \*origin, const char \*host\)/);
  assert.ok(nativeTest.includes('RUN_TEST(test_fa_origin_allowed);'), 'native origin-test ontbreekt');
});

test('LCD-geometry is 20x4', () => {
  assert.ok(ino.includes('static const int LCD_COLUMNS = 20;'));
  assert.ok(ino.includes('static const int LCD_ROWS = 4;'));
  assert.ok(ino.includes('LiquidCrystal_I2C(lcdAddr, LCD_COLUMNS, LCD_ROWS)'));
});

test('refreshLcd schrijft vier volledig gepade rijen', () => {
  const lcd = section(ino, 'static void refreshLcd()', 'void setup()');
  assert.ok(lcd.includes('char line[LCD_COLUMNS + 1];'));
  assert.ok(lcd.includes('char text[LCD_COLUMNS + 1];'));
  for (const row of ['0, 0', '0, 1', '0, 2', '0, 3']) {
    assert.ok(lcd.includes(`setCursor(${row})`), `rij ${row} ontbreekt`);
  }
  assert.equal((lcd.match(/faPadRow\(/g) || []).length, 4, 'alle vier rijen moeten gepaded worden');
  assert.ok(lcd.includes('INA: TIDAK ADA'), 'geen gefabriceerde INA-data bij afwezigheid');
});

test('groene LED is initieel uit', () => {
  assert.ok(ino.includes('static bool greenOn = false;'), 'greenOn moet false starten');
  assert.ok(ino.includes('digitalWrite(PIN_LED_GREEN, LOW);'), 'groene LED moet LOW bij setup');
});

test('p_mw-sentinel wordt door status en MQTT gebruikt', () => {
  assert.equal((ino.match(/inaOk \? milliWatt : -1\.0/g) || []).length, 3);
});

test('dashboard toont N/A bij ontbrekende INA219', () => {
  assert.ok(ino.includes("s.p_mw < 0 ? 'N/A'"));
});

test('grafiek toont N/A en filtert de sentinel', () => {
  assert.ok(ino.includes("mw < 0 ? 'N/A' : mw.toFixed(0)"));
  assert.ok(ino.includes("$('power').textContent = s.p_mw < 0 ? 'N/A' : s.p_mw.toFixed(0) + ' mW'"));
  assert.ok(ino.includes('for (const x of h) body.appendChild(row(x.t, x.mw, x.wet));'));
});

test('historie en CSV verbergen afwezigheid niet als nul', () => {
  assert.ok(ino.includes('hist[histHead].mw = inaOk ? milliWatt : -1.0f;'));
  assert.ok(ino.includes('"%lu,NA,%s\\n"'), 'CSV moet NA schrijven');
});

test('API-contract van 23 sleutels en unieke MQTT-aliassen', () => {
  const body = section(ino, 'buildStatusJson(char *buf', 'static void buildMqttStatusJson(char *buf');
  const keys = [...body.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]);
  assert.equal(new Set(keys).size, 23, '/api/status moet precies 23 sleutels hebben');
  const mqtt = section(ino, 'static void buildMqttStatusJson(char *buf', '#endif  // FLOODALERT_ENABLE_MQTT');
  const aliases = [...mqtt.matchAll(/\\"([a-z0-9_]+)\\":/g)].map((m) => m[1]);
  assert.equal(aliases.length, new Set(aliases).size, 'MQTT-aliassen mogen niet dubbel zijn');
  for (const alias of aliases) {
    assert.ok(!keys.includes(alias), `MQTT-alias ${alias} mag niet in status herhaald worden`);
  }
});

test('documentatie beschrijft de -1-semantiek', () => {
  assert.match(readme, /-1/);
  assert.match(security, /-1/);
});
