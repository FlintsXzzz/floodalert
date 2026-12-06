# Peta Modul FLOODALERT

**Terakhir diperbarui:** 2026-12-06
**Peta terkait:** [INDEX.md](INDEX.md) · [ARCHITECTURE.md](ARCHITECTURE.md) ·
[FILES.md](FILES.md)

Daftar ekspor di sini representatif. Tabel mesin status lengkap dan semua
kontrak yang dikunci tes ada di
[`firmware/FLOODALERT/codemap.md`](../../firmware/FLOODALERT/codemap.md).

---

## FLOODALERT.ino — glue perangkat keras

**Purpose**: Sketch ESP32: GPIO/ADC/I2C/WiFi/HTTP/NVS/OTA dan orkestrasi
`setup()`/`loop()` non-blok. Tidak mengambil keputusan murni sendiri.

**Location**: `firmware/FLOODALERT/`

**Key Files**:
- `FLOODALERT.ino` — glue hardware, pin, NVS, rute HTTP, sampling, LCD, OTA
- `secrets.example.h` — templat rahasia/define (semua dikomentari); salin ke
  `secrets.h` yang di-gitignore
- `public_key.example.h` — templat kunci publik OTA bertanda tangan

**Dependencies**:
- `logic.h` (selalu), `web_ui.h`, `secrets.h` bila ada
- `logic4.h` + `level_sampling.h` hanya bila `FLOODALERT_MODE_4LEVEL`
- `mqtt.h` di akhir berkas (guard di dalamnya)
- Arduino ESP32: `Wire`, `WiFi`, `WebServer`, `ESPmDNS`, `Preferences`,
  `LiquidCrystal_I2C`, `ArduinoOTA`, `PubSubClient` (opsional per flag)

**Exports** (fungsi statis internal; `setup`/`loop` adalah titik masuk Arduino):
- `sampleSensor()`, `sampleHistory()` — sampling ADC dan ring histori
- `buildStatusJson(buf, size, mqttExtras)`, handler `handleStatus/Config/Override/History/Export/Chart/Root`
- `persistState()`, `initApPass()`, `startAccessPoint()`, `registerMdns()`
- `otaSetup()`/`otaHandle()`, `authAllowedNow()`, `originAllowed()`, `refreshLcd()`

**Usage Example**:
```cpp
#include "logic.h"
// loop() memanggil sampleSensor() -> faWetDecision(...) -> faOutputPolicy(...)
// lalu menulis GPIO25/26/27; tidak ada delay() di loop().
```

---

## logic.h — logika murni mode default

**Purpose**: Semua keputusan murni tanpa Arduino: ADC/median-5, histeresis,
kebijakan output, mode, auth/token/origin, validasi sandi/kredensial, topik
dan entitas MQTT, mesin status, dan seni ASCII LCD.

**Location**: `firmware/FLOODALERT/logic.h`

**Key Files**:
- `logic.h` — satu-satunya berkas modul ini; `tests/native` mengompilasinya
  di host dengan include path yang sama

**Dependencies**:
- Hanya header C standar (`stdint.h`, `stddef.h`, `stdio.h`, `string.h`, …)

**Exports** (kelompok representatif):
- Sampling/keputusan: `faSampleWindowPush/Ready/Median`, `faMedian5`,
  `faApplySensorPolarity`, `faAdcToVoltsCalibrated`, `faSensorValid`,
  `faWetDecision`, `faValidThreshold`, `faOutputPolicy`
- Mesin status: `faNextSensorState`, `faNextAlarm`, `faNextNetState`,
  `faNextPersist`, `faNextAuthState`, `faNextOtaState`, `faNextMqttState`
  beserta kunci Serial `fa…StateKey()`
- Keamanan HTTP: `faOriginAllowed`, `faTokenEquals`, `faAuthBackoffMs`,
  `faValidConfiguredToken`, `faValidApPass`, `faValidOtaPass`,
  `faValidCookieValue`, `faFindCookieValue`
- Mode/MQTT: `FaMode` (`FA_MODE_AUTO/SILENT/TEST`), `faParseMode`,
  `faMqttConfigured`, `faMqttDeviceId`, `faMqttEntities`, `faMqttTopic`,
  `faMqttNextBackoffMs`, `faBuildDiscoveryConfig`
- LCD: `FaLcdState`, `faLcdChooseState`, `faPadRow`, `faLcdArtRow`,
  `faLcdProgressBar`, `faLcdSpinnerChar`

**Usage Example**:
```cpp
#include "logic.h"
bool wet = faWetDecision(raw, sensorOn, sensorOff, wasWet);
FaOutputs out = faOutputPolicy(wet, alarmOn, mode, sensorFault);
```

---

## logic4.h + level_sampling.h — mode 4-level

**Purpose**: `logic4.h` adalah logika murni empat tingkat digital;
`level_sampling.h` adalah glue pin/filter/pembacaan yang mengisi global
bersama firmware. Keduanya hanya menghasilkan kode di balik
`FLOODALERT_MODE_4LEVEL` (ADR-0002).

**Location**: `firmware/FLOODALERT/`

**Key Files**:
- `logic4.h` — filter kanal, polaritas, fault, label/bar level, histeresis level
- `level_sampling.h` — peta `LEVEL_PINS` (GPIO32/33/34/35), `PIN_LEVEL_STROBE`,
  `LevelChannel`, `sampleLevels()`; berkas ini ada di working tree saat peta
  ini dibuat (lihat catatan di [FILES.md](FILES.md))

**Dependencies**:
- `logic4.h` ← `level_sampling.h` ← `FLOODALERT.ino` (setelah global bersama)
- Peta pin wajib sama dengan `CHANNEL_GPIO` di dashboard; dijaga tes kontrak

**Exports**:
- `FaLevel` (`FA_NORMAL/WASPADA/SIAGA/BAHAYA`), `FaDebouncer`, `FaInputConfig`
- `faLevelFilterInitDebounced`, `faLevelFilterInitPulse`, `faLevelFilterUpdate`
- `faLevelHystInit/Update`, `faStatusLevel`, `faHighestWetElectrode`,
  `faLevelFault`, `faLevelName`, `faWaterLevelLabel`, `faAlarmOutputs`

**Usage Example**:
```cpp
// Di level_sampling.h, di dalam #if defined(FLOODALERT_MODE_4LEVEL):
levelActive[i] = faLevelFilterUpdate(&levelChannels[i].filter, act, millis());
levelStatus = faLevelHystUpdate(&levelHyst, faStatusLevel(levelActive), 1, 2);
```

---

## mqtt.h — MQTT dan Home Assistant

**Purpose**: Koneksi broker, LWT, discovery 7 entitas, telemetri status.
Seluruh isinya tetap di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.

**Location**: `firmware/FLOODALERT/mqtt.h`

**Key Files**:
- `mqtt.h` — `mqttInit`, `faMqttConnect`, `faMqttAnnounce`, `mqttLoop`

**Dependencies**:
- `logic.h` (topik, entitas, backoff, device id), `PubSubClient`, `WiFi`
- Global `netState`, `buildStatusJson` dari `FLOODALERT.ino` (karena itu
  di-include di akhir `.ino`)

**Exports**:
- `mqttInit(nodeId)` — dipanggil dari `setup()` bila terkonfigurasi
- `mqttLoop()` — no-op kecuali `netState == NET_STA`
- `faMqttConnect()`/`faMqttAnnounce()` — LWT + 7 entitas retained

**Usage Example**:
```ini
; platformio.ini env esp32dev-mqtt:
-D FLOODALERT_ENABLE_MQTT
-D FLOODALERT_BROKER='"192.0.2.10"'   ; TEST-NET-1, hanya uji kompilasi CI
```

---

## web_ui.h — halaman bawaan perangkat

**Purpose**: HTML statis dashboard mini dan chart yang dilayani ESP32,
tanpa CDN.

**Location**: `firmware/FLOODALERT/web_ui.h`

**Key Files**:
- `web_ui.h` — `INDEX_HTML` (literal pertama, batas 8192 B) dan
  `CHART_HTML` (batas 4096 B) sebagai literal mentah `PROGMEM`

**Dependencies**:
- Di-include `FLOODALERT.ino`; baris `function` di JS diindentasi satu spasi
  agar `ino2cpp` PlatformIO tidak membacanya sebagai prototipe C++

**Exports**:
- `INDEX_HTML`, `CHART_HTML`

**Usage Example**:
```cpp
#include "web_ui.h"   // server.send(200, "text/html", INDEX_HTML);
```

---

## Konfigurasi build firmware

**Purpose**: Dua jalur build yang menghasilkan firmware yang sama.

**Location**: `firmware/FLOODALERT/`

**Key Files**:
- `platformio.ini` — tepat empat env (`esp32dev`, `esp32dev-mqtt`,
  `esp32dev-ota`, `esp32dev-mqtt-ota`), sequential
- `sketch.yaml` — profil arduino-cli `floodalert`
  (`esp32:esp32:esp32`, versi pustaka tetap)

**Dependencies**:
- Paket LCD berbeda per jalur: PlatformIO `LiquidCrystal_I2C` 1.1.4 vs
  arduino-cli `LiquidCrystal I2C` 1.1.2 — jangan disamakan tanpa menguji
  kedua jalur

**Exports**:
- Target build: `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`,
  `esp32dev-mqtt-ota` (env `-ota` hanya untuk CI, sandi contoh publik)

**Usage Example**:
```bash
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT
pio run -d firmware/FLOODALERT -e esp32dev   # jalankan env satu per satu
```

---

## Tes native (host)

**Purpose**: Unit test logika murni di host tanpa perangkat keras.

**Location**: `tests/native/`

**Key Files**:
- `platformio.ini` — env `native`, Unity, include path ke firmware
- `test/test_logic/test_logic.cpp` — menguji `logic.h`
- `test/test_logic4/test_logic4.cpp` — menguji `logic4.h`

**Dependencies**:
- Header firmware yang sama persis dengan yang dipakai `.ino`

**Exports**:
- Target: `pio test -d tests/native -e native`

**Usage Example**:
```bash
pio test -d tests/native -e native
```

---

## Tes repo (kontrak)

**Purpose**: Kontrak teks antar-berkas. Loop cepat utama saat mengedit
dokumen/tes (±0,3 dtk).

**Location**: `tests/repo/`

**Key Files**:
- `firmware.test.js` — pin, kunci NVS, kunci `/api/status`, literal HTML,
  kesamaan peta GPIO firmware↔dashboard
- `proposal.test.js` — BAB I–V, placeholder, RAB
- `hygiene.test.js` — token terlarang dan enam perintah verifikasi
- `behavioral.test.js`, `regression.test.js` — perilaku sampling dan regresi
- `mqtt.test.js` — MQTT opt-in, buffer, LWT
- `github-coordination.test.js` — ada di working tree saat peta ini dibuat;
  menguji skrip dengan nama yang sama di `scripts/`

**Dependencies**:
- Membaca berkas repo sebagai teks; tidak mem-build firmware

**Exports**:
- Target: `node --test tests/repo/*.test.js`

**Usage Example**:
```bash
node --test tests/repo/*.test.js
```

---

## CI

**Purpose**: Menjalankan enam perintah verifikasi di GitHub Actions.

**Location**: `.github/workflows/ci.yml`

**Key Files**:
- `ci.yml` — job `proposal-guard` (blok bash-nya sama dengan
  `tests/repo/proposal.test.js`), `arduino-build`, `platformio-matrix`,
  `secrets-matrix`, `native-tests`, `repo-tests`
- `CODEOWNERS`, `SECURITY.md`, `dependabot.yml`, `ISSUE_TEMPLATE/*`,
  `PULL_REQUEST_TEMPLATE.md`

**Dependencies**:
- Keenam perintah di `docs/QUALITY-BAR.md`; `p > 90.0` dijaga di build

**Exports**:
- Hasil CI per push/PR; dashboard dan CadQuery tidak dijalankan CI

**Usage Example**:
```bash
# Guard proposal lokal = blok bash job proposal-guard di ci.yml
```

---

## Dashboard web (`dashboard/`)

**Purpose**: Aplikasi React/Vite/TypeScript terpisah untuk memantau level
air. Demo (data simulasi) adalah default dan selalu berlabel; mode live
hanya cocok dengan firmware `FLOODALERT_MODE_4LEVEL`.

**Location**: `dashboard/src/`

**Key Files**:
- `domain/levels.ts` — aturan level, peta GPIO, deteksi fault
- `domain/types.ts` — model bersama (`Level`, `SensorChannel`, `LevelSnapshot`, …)
- `data/source.ts` — antarmuka `FloodSource` + konstanta timing `LINK`
- `data/mock/simulator.ts`, `data/mock/seed.ts` — sumber demo dan histori 24 jam
- `data/http/httpSource.ts`, `data/http/parseStatus.ts` — polling + validasi kontrak
- `state/store.ts` — state aplikasi dan wiring sumber data
- `state/alertEngine.ts` — aturan alert murni
- `components/`, `views/` — `Overview`, `Sensors`, `Alerts`, `Device`, `History`

**Dependencies**:
- `react`, `react-dom`, `lucide-react`; dev: Vite, TypeScript, Vitest, Tailwind
- Kontrak live: kunci `water_level`, `sensors.level_1..4` di `/api/status`
  (lihat `dashboard/docs/API-CONTRACT.md`)

**Exports**:
- `LEVELS`, `levelDef`, `deriveLevel`, `channelsForLevel`, `makeChannels` (domain)
- `FloodSource`, `LINK` (data), `createDemoSource`, `SCENARIOS` (mock),
  `createHttpSource`, `parseStatus`, `ContractError` (http)
- `useApp`, `connect`, `actions` (state); `alertsForChange`, `needsAttention` (alert)

**Usage Example**:
```ts
import { deriveLevel } from './domain/levels';
deriveLevel([true, true, false, false]);
// → { level: 2, consistent: true, suspect: [] }
```

Skrip di luar enam perintah repo — jalankan dari folder `dashboard/`:
`typecheck`, `test`, `build`. Install dengan
`npm install --no-package-lock` agar tidak lahir lockfile tak terignore.

---

## Enclosure OpenSCAD

**Purpose**: Geometri kotak elektronik yang dapat dicetak (jalur utama).

**Location**: `hardware/enclosure/`

**Key Files**:
- `floodalert_case.scad` — variabel ukuran + modul `case()` dan `lid()`
- `params.csv` — lembar kerja pengukuran (`nilai_terukur` diisi dari ukur nyata)
- `README.md` — orientasi cetak dan gate sebelum cetak

**Dependencies**:
- OpenSCAD; STL hasil export sengaja tidak disimpan di repo

**Exports**:
- Modul `case()` (badan, penyangga, gland, USB/DC, ventilasi) dan `lid()`
  (bukaan LCD, lubang LED/buzzer)

**Usage Example**:
```scad
// Rentang ukur nyata: isi params.csv, salin ke variabel atas .scad,
// render dua modul, lalu export STL (tidak di-commit).
case();
translate([0, case_y + 12, 0]) lid();
```

---

## Enclosure CadQuery (suplemen Rev B)

**Purpose**: Sumber CadQuery untuk model produk Rev B. Bukan pengganti jalur
OpenSCAD; lihat `hardware/enclosure/cadquery/README-IMPORT.md`.

**Location**: `hardware/enclosure/cadquery/cad/`

**Key Files**:
- `params.py` — satu-satunya sumber dimensi; angka `[PH]` wajib diukur ulang
- `parts.py` — bagian (`base`, `cover`, `sensor_assembly_parts`, …)
- `geom.py` — primitifa geometri (`box`, `rbox`, `cyl`, …)
- `build.py` — perakitan dan export STEP/STL/GLB (tidak disimpan)
- `drawings.py` — lembar gambar; `validate.py` — validasi solid/volume

**Dependencies**:
- `cadquery` + OCP (tidak ada di CI); tanpa runtime, verifikasi berhenti di
  syntax check dan dilaporkan NOT RUN

**Exports**:
- Fungsi bagian di `parts.py`, grup produk di `build.py`
  (`product_groups`, `to_assembly`, `export_glb`)

**Usage Example**:
```bash
# Dari hardware/enclosure/cadquery/, bila cadquery terpasang:
python3 -m cad.build        # export dibuat ulang; hasil tidak disimpan
```

Perubahan dimensi hanya lewat `cad/params.py`. Mengimpor modul-modul ini
menulis `__pycache__/` (sudah di-gitignore).

---

## Skrip koordinasi GitHub (working tree)

**Purpose**: Skrip satu berkas untuk koordinasi issue/pr di GitHub CLI.

**Location**: `scripts/github-coordination.js` — ada di working tree saat
peta ini dibuat dan belum terlacak git; pasangannya
`tests/repo/github-coordination.test.js`.

**Key Files**:
- `scripts/github-coordination.js` — CLI koordinasi (label, status review)

**Dependencies**:
- Node.js; tanpa snapshot basis data lokal

**Exports**:
- CLI: `node scripts/github-coordination.js --help`

**Usage Example**:
```bash
node scripts/github-coordination.js --help   # keluar 0 dan mencetak Usage
```
