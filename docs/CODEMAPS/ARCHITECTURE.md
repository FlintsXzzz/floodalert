# Peta Arsitektur FLOODALERT

**Terakhir diperbarui:** 2026-12-06
**Peta terkait:** [INDEX.md](INDEX.md) · [MODULES.md](MODULES.md) ·
[FILES.md](FILES.md) · [codemap.md](../../codemap.md)

## Gambaran sistem

FLOODALERT adalah alat peraga peringatan ketinggian air untuk Ujian Praktik
Fisika Kelompok 2 (SMAN Cahaya Madani Banten Boarding School, 2026/2027):
ESP32 DevKit membaca sensor, memutuskan normal/bahaya, lalu menggerakkan LED,
buzzer, dan LCD 2004 (20×4) I²C. Repositori sudah pada keselarasan penuh
0.2.0 — proposal, firmware, tes, CI, enclosure, dan dokumentasi.

```text
                         ┌────────────────────────────┐
  Sensor air (nyata)     │  ESP32 DevKit (firmware)   │
  ─────────────────────► │  firmware/FLOODALERT/      │
                         │                            │
  Mode default:          │  FLOODALERT.ino (glue HW)  │
    GPIO34 konduktivitas │   ├─ logic.h      (murni)  │
    (ADC1, input-only)   │   ├─ logic4.h     (murni,  │
  Mode 4-level (ADR-0002)│   │    hanya -DFLOODALERT_ │
    pin profil = L1–L4   │   │    MODE_4LEVEL)        │
    input digital        │   ├─ level_sampling.h      │
                         │   │    (glue 4-level)      │
                         │   ├─ mqtt.h (guard MQTT)   │
                         │   └─ web_ui.h (HTML statis)│
                         └─────────────┬──────────────┘
              ┌────────────────────────┼─────────────────────────┐
              ▼                        ▼                         ▼
   GPIO25 buzzer (mode default)   LCD 2004 I2C            WebServer :80
   GPIO26 LED merah / GPIO27 hijau  GPIO21/22, 0x27/0x3F   /api/status
   (mode 4-level: LED level +       FaLcdState, prioritas  20 kunci default,
    buzzer milik papan transistor, alarm > fault > …       +15 kunci 4-level
    ESP32 hanya membaca)                                   NVS: sensor_on/
                                                           sensor_off/delay_s/
                                                           mode/token/ap_pass
              ▲                        ▲                         ▲
              └──────── dashboard/ (React/Vite/TS, terpisah) ─────┘
                         demo default; live hanya untuk
                         build FLOODALERT_MODE_4LEVEL
                         poll GET /api/status tiap 2 dtk

  MQTT (opsional, FLOODALERT_ENABLE_MQTT) ──► broker ──► Home Assistant
                                                   (7 entitas discovery)
  OTA (opsional, FLOODALERT_OTA_PASS valid) ──► port 8266, floodalert.local
  WiFi STA gagal/kosong ──► AP FLOODALERT-XXXX (fallback provisioning)

  Jalur fisik terpisah (tidak menjalankan kode):
    ukur komponen ──► params.csv ──► floodalert_case.scad ──► OpenSCAD ──► STL
                     cadquery/cad/params.py ──► CadQuery Rev B (suplemen)
```

## Alur data utama

### 1. Mode default satu tingkat (perilaku utama)

`loop()` non-blok tanpa `delay()`, dipacu `millis()`:

```text
analogRead(GPIO34) tiap ADC_SUBSAMPLE_MS
  → FaSampleWindow (median 5, logic.h) → polaritas FLOODALERT_SENSOR_INVERT
  → faAdcToVoltsCalibrated + faSensorValid  (menghasilkan sensor_fault)
  → faWetDecision: histeresis SENSOR_ON/SENSOR_OFF dari NVS
      (contoh firmware bukan nilai final; selisih wajib 10–20% dari SENSOR_ON)
  → faNextAlarm (mode auto/silent/test + hold delay_s)
  → faOutputPolicy → FaOutputs {redOn, greenOn, buzzerOn}
  → digitalWrite GPIO26 (merah, saat bahaya), GPIO27 (hijau, saat normal),
    GPIO25 (buzzer, saat bahaya)
```

LCD tidak pernah memutuskan alarm: `faLcdChooseState` di `logic.h` memilih
layar dengan prioritas alarm air > sensor rusak > monitor > info >
splash/boot, dan `refreshLcd()` di `.ino` hanya merender hasilnya
(`STATUS: AMAN` / `AIR TINGGI!` / `!! SENSOR FAULT !!`, tepat 20 karakter
ASCII per baris).

### 2. Mode 4-level opsional (`-DFLOODALERT_MODE_4LEVEL`, ADR-0002)

Empat elektroda digital (pin profil `pin_profile.h`) dibaca `sampleLevels()` di
`level_sampling.h` (glue), difilter per kanal oleh `logic4.h` (murni:
debounce 3 sampel; kanal strobo GPIO34 memakai jendela pulsa), lalu
`faLevelHystUpdate` menahan flap. Hasilnya dijembatani ke variabel yang sama
(`wet`, `alarmOn`, `sensorFault`, status, LCD, MQTT) sehingga tidak ada jalur
keputusan kedua. ESP32 tidak menggerakkan LED level/buzzer mode ini — itu
milik rangkaian transistor papan; GPIO25/26/27 tidak di-drive.

Polaritas, titik sadap, dan urutan wiring masih berstatus `VERIFIKASI:`
sampai pengukuran nyata di `docs/calibration.md` §7.

### 3. Web di perangkat dan dashboard terpisah

| Jalur | Konsumen | Kontrak |
|---|---|---|
| `GET /api/status` | `web_ui.h` bawaan, MQTT, dashboard live | 20 kunci mode default (termasuk `sensor_fault`); builder 4-level menambah 15 kunci (gabungan tekstual 35) |
| `GET /api/history`, `GET /api/export` | halaman `/chart`, unduhan CSV | ring 60 sampel, kolom `t,raw,v,wet` |
| `POST /api/config`, `POST /api/override` | halaman bawaan | hanya POST; Origin harus cocok persis scheme+authority (`faOriginAllowed`), else `Origin ditolak`; GET tidak boleh memutasi |
| `dashboard/` (Vite) | browser di luar perangkat | demo (mock) sebagai default; mode live hanya cocok dengan firmware `FLOODALERT_MODE_4LEVEL` — kunci `water_level` & `sensors.level_1..4` tidak ada di build default sehingga `parseStatus` menolak dengan `ContractError`. Jangan melonggarkan parser tanpa keputusan kontrak di `dashboard/docs/API-CONTRACT.md` |

`platformio.ini` wajib tetap tepat empat env dan broker TEST-NET-1
`192.0.2.10` muncul dua kali hanya untuk uji kompilasi CI.

### 4. Jaringan, persistensi, MQTT, OTA

- WiFi: STA dari `secrets.h`; gagal/kosong → AP `FLOODALERT-XXXX` (4 hex MAC
  terakhir pada SSID; sandi AP bukan turunan MAC — acak 128-bit tersimpan di
  NVS kunci `ap_pass`, atau `FLOODALERT_AP_PASS` yang lolos validasi; sandi
  hanya dicetak ke Serial lokal).
- NVS namespace `floodalert`: kunci `sensor_on`, `sensor_off`, `delay_s`,
  `mode`, `token`, `enrolled`, `ap_pass`. `persistState()` hanya menulis
  kunci yang berubah.
- MQTT hanya terkompilasi bila `FLOODALERT_ENABLE_MQTT` + `FLOODALERT_BROKER`
  aktif; seluruh `mqtt.h` utuh di dalam guard itu. Discovery Home Assistant
  7 entitas retained; telemetri memakai JSON status yang sama.
- OTA hanya aktif bila `FLOODALERT_OTA_PASS` memenuhi aturan di
  `firmware/FLOODALERT/codemap.md`; OTA bertanda tangan opsional fail-closed
  tanpa `public_key.h`.

### 5. Enclosure dan kalibrasi (jalur fisik)

Ukuran nyata diisi di `hardware/enclosure/params.csv` lalu disalin ke
variabel di `floodalert_case.scad` (modul `case()` + `lid()`); hasil STL
sengaja tidak disimpan. `hardware/enclosure/cadquery/cad/` adalah sumber
CadQuery Rev B suplemen — dimensi hanya lewat `cad/params.py`, angka `[PH]`
adalah estimasi foto yang wajib diukur ulang, dan hasil export dibuat ulang
dari `cad/` (runtime CadQuery tidak ada di CI; tanpa runtime, verifikasi
berhenti di syntax check dan dilaporkan NOT RUN).

Semua ambang dan besaran V/I/R/P berasal dari pengukuran nyata; prosedurnya
di [`docs/calibration.md`](../calibration.md).

## Batas dan kepercayaan

| Batas | Aturan |
|---|---|
| Frontend vs perangkat | Dashboard tidak terikat pada enam perintah verifikasi repo; jalankan skrip di `dashboard/package.json` dari folder `dashboard/` |
| Jaringan | Perangkat untuk trusted LAN; token bukan pengganti TLS |
| Rahasia | `secrets.h` dan `public_key.h` di-gitignore, disalin dari berkas `.example.h`; kunci privat OTA bertanda tangan disimpan di luar repo |
| Build CI untuk OTA | Env `-ota` memakai sandi contoh publik hanya untuk kompilasi CI — jangan pernah di-flash ke perangkat nyata |
| Keputusan vs tampilan | `logic.h`/`logic4.h` bebas Arduino dan dapat diuji di host; LCD tidak memengaruhi keputusan alarm |
| Hardware gate | LCD 2004 I²C wajib (verifikasi dari foto bagian belakang LCD; LCD paralel 16 pin = stop); SDA/SCL ≤3,6 V; satu sumber 5 V teratur |

## Matriks build

| Jalur | Konfigurasi | Catatan |
|---|---|---|
| arduino-cli | profil `floodalert` di `sketch.yaml`, FQBN `esp32:esp32:esp32` | pustaka LCD `LiquidCrystal I2C` 1.1.2 |
| PlatformIO | tepat 4 env di `platformio.ini`: `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, `esp32dev-mqtt-ota` | pustaka LCD `LiquidCrystal_I2C` 1.1.4; env wajib sequential satu per satu; flash ≤90% |
| PlatformIO native | `tests/native/platformio.ini`, env `native` | mengompilasi header firmware yang sama di host (`-I../../firmware/FLOODALERT`) |
| Dashboard | `dashboard/package.json` (`typecheck`, `test`, `build`) | di luar enam perintah; install `npm install --no-package-lock` |

Dua jalur build memakai paket LCD berbeda dan terpisah; jangan menyamakan
versi tanpa menguji kedua jalur. Enam perintah verifikasi yang mengikat ada
di [`docs/QUALITY-BAR.md`](../QUALITY-BAR.md).

## Relasi antar-area

```text
proposal_FLOODALERT_Kelompok_2.md ── kontrak dokumen ──► tests/repo/proposal.test.js
firmware/FLOODALERT/logic.h ── include path ──► tests/native (test_logic)
firmware/FLOODALERT/logic4.h ── include path ──► tests/native (test_logic4)
firmware/FLOODALERT/level_sampling.h LEVEL_PINS ──kontrak teks──► tests/repo/firmware.test.js
dashboard/src/domain/levels.ts CHANNEL_GPIO ────kontrak teks──► (peta yang sama)
firmware/FLOODALERT/*.h/*.ino ── dibaca sebagai teks ──► tests/repo/*.test.js
firmware + tests + proposal ──► .github/workflows/ci.yml
        (proposal-guard, arduino-build, platformio-matrix,
         secrets-matrix, native-tests, repo-tests)
hardware/enclosure ── pinout harus cocok ──► firmware/FLOODALERT (GPIO34/25/26/27, GPIO21/22)
```

Pintu masuk kerja agen: `/build-floodalert`, yang mengikuti `AGENTS.md` lalu
`docs/QUALITY-BAR.md`. Lihat juga
[`docs/lcd-ascii-ui.md`](../lcd-ascii-ui.md),
[`docs/visualisasi.md`](../visualisasi.md), dan
[`docs/monitor-preview.html`](../monitor-preview.html).
