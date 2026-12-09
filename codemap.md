# codemap.md — FLOODALERT (atlas repositori)

## Responsibility
**FLOODALERT** — proposal Ujian Praktik Fisika Kelompok 2 (SMAN Cahaya Madani
Banten Boarding School, 2026/2027) + alat peraga peringatan ketinggian air:
sensor konduktivitas di GPIO34, ESP32 DevKit, LCD 2004 (20x4) I2C, LED
merah/hijau, buzzer. Mode default satu tingkat peringatan saja: normal atau bahaya; tidak ada
level WARNING/DANGER tambahan. Mode 4-level opsional (`FLOODALERT_MODE_4LEVEL`, ADR-0002)
menambah label level dari empat elektroda digital (profil pin di `pin_profile.h`: default GPIO32–35, MiniKit GPIO25/18/27/32). Semua tegangan/arus/daya/ambang berasal dari
pengukuran nyata (`docs/calibration.md`).

Repo **sudah pada keselarasan penuh 0.2.0** — proposal, firmware, tes, CI,
enclosure, dokumentasi; perubahan berikutnya memperbaiki yang sudah ada, tidak
ada tahap yang "akan lahir". Bahasa dokumen Indonesia. Sumber kebenaran:
`proposal_FLOODALERT_Kelompok_2.md` (dokumen), `firmware/FLOODALERT/` (perilaku),
`tests/repo/*.test.js` (kontrak ditegakkan), `docs/QUALITY-BAR.md` (definisi
selesai), `AGENTS.md` (instruksi agen + batasan desain yang mengikat).

## Design
- **Sumber kebenaran berlapis:** proposal dokumen; firmware ESP32 arduino-cli +
  PlatformIO (`firmware/FLOODALERT/`); tes native host (`tests/native`); tes
  kontrak repo (`tests/repo`); CI `.github/workflows/ci.yml`; enclosure
  OpenSCAD parametrik (`hardware/enclosure/`).
- **Firmware:** lapisan glue perangkat keras `FLOODALERT.ino` memanggil logika
  murni tanpa Arduino `logic.h`; mesin status LCD murni `FaLcdState`; histeresis
  satu-tingkat `faWetDecision`; kebijakan output `faOutputPolicy`; `logic4.h`
  di-include firmware hanya pada build `FLOODALERT_MODE_4LEVEL`; MQTT `mqtt.h` di-guard; HTML `web_ui.h`.
- **Mesin status:** transisi murni per mesin di `logic.h` (`faNextSensorState`,
  `faNextAlarm`, `faNextNetState`, `faNextPersist`, `faNextAuthState`,
  `faNextOtaState` B-lite, `faNextMqttState`) dengan kunci Serial
  `fa...StateKey()`; LCD `FaLcdState` dan `BootPhase` dipertahankan apa
  adanya. Tabel transisi lengkap per mesin ada di subsection
  "Mesin status murni" pada `firmware/FLOODALERT/codemap.md`; nilai enum tak
  dikenal pada semua kunci state didefaultkan secara aman dan teruji di
  `tests/native`.
- **Verifikasi = enam perintah** di `docs/QUALITY-BAR.md` (tidak mengarang
  perintah lain); env PlatformIO **sequential**; compile lolos bukan bukti
  fisik — hardware gate hanya dengan bukti pengukuran nyata; fast loop
  `node --test tests/repo/*.test.js`.
- **Aturan kontrak yang sering terlewat:** `tests/repo/firmware.test.js` mengunci
  peta pin, kunci NVS `sensor_on`/`sensor_off`/`delay_s`/`mode`, `/api/status`
  tepat 20 kunci mode default (35 gabungan tekstual incl mode 4-level) incl `sensor_fault`, `loop()` tanpa `delay()`,
  `ACTION_GATE_MS = 300UL`, literal `R"slx(...)"` `INDEX_HTML` (literal pertama,
  batas 8192 B) + `CHART_HTML` (batas 4096 B); `/api/config` + `/api/override`
  hanya POST + `faOriginAllowed`; `mqtt.h` utuh di `#if defined(FLOODALERT_ENABLE_MQTT)`;
  `platformio.ini` tepat empat env + broker TEST-NET-1 `192.0.2.10` dua kali +
  `p > 90.0`; `logic.h` bebas Arduino; `hygiene.test.js` memindai hampir semua
  berkas teks (termasuk `codemap.md`) menolak token komponen proyek pendahulu +
  `batasAir = 1500` (bukan nilai final; perlu marker `bukan nilai final`); JS `function` di HTML satu spasi; placeholder `[Isi]` +
  `[TEMPAT LOGO RESMI SEKOLAH]`; angka RAB `Rp168.000`/`Rp203.000`; baris `function`;
  `.pio/`, `secrets.h`, `public_key.h`, `*.stl`, `*.ino.cpp` tidak di-commit.
- **Hardware gate:** LCD wajib + verifikasi dari foto bagian belakang LCD (LCD
  paralel 16 pin = hentikan, redesain; tidak membuat varian firmware kedua);
  SDA/SCL ≤3,6 V; satu sumber 5 V teratur; pin LCD I2C 0x27/0x3F; `*.stl` tidak
  disimpan; `params.csv` → `.scad`.

## Flow
**Sensor→keluaran:** `loop()` non-blok tanpa `delay()`; subsample ADC → median-5
→ polaritas `FLOODALERT_SENSOR_INVERT` → kalibrasi volt + `sensor_fault` →
histeresis `SENSOR_ON`/`SENSOR_OFF` (NVS, contoh 10-20%) → `faWetDecision` →
`alarm` (mode test/silent/auto; hold `delay_s`) → `faOutputPolicy` → LED merah
GPIO26 + buzzer GPIO25 saat air melewati ambang; LED hijau GPIO27 saat normal;
LCD `STATUS: AMAN` / `AIR TINGGI!` / `!! SENSOR FAULT !!`, 20 karakter/ASCII;
prioritas alarm > sensor rusak > monitor > info > splash; `ACTION_GATE_MS`.
**Web:** `/api/status`, `/api/history`, `/api/export`, `/chart`, `/`; POST-only
`/api/config`, `/api/override`; token + cookie `floodalert_auth`; `faOriginAllowed`.
**WiFi/OTA/MQTT:** STA → fallback AP `FLOODALERT-XXXX`; mDNS `floodalert.local`;
OTA port 8266; MQTT + 7 entitas Home Assistant opsional.
**Enclosure:** ukur → `params.csv` → `.scad` → OpenSCAD → STL (tidak di-commit)
→ cetak + gate perakitan.
**Kalibrasi:** nilai contoh `SENSOR_ON`/`SENSOR_OFF` bukan nilai final; prosedur
`docs/calibration.md`. Riset prior art:
`docs/research/2026-11-29-prior-art-open-source.md` +
`docs/research/2026-11-29-proprietary-prior-art.md`. Visualisasi:
`docs/visualisasi.md`, `docs/monitor-preview.html`. Pintu masuk kerja:
`/build-floodalert`. RAB `Rp168.000`/`Rp203.000` terkunci tes.

## Integration
- Firmware memakai Arduino core ESP32, `Wire`, `WiFi`, `WebServer`, `ESPmDNS`,
  `Preferences`, `LiquidCrystal_I2C` (PlatformIO) / `LiquidCrystal I2C`
  (arduino-cli, versi terpisah), `ArduinoOTA`, `PubSubClient`; `logic.h` C murni;
  `secrets.h` (di-gitignore) dari `secrets.example.h`; tanpa `secrets.h` build +
  AP fallback. `esp32dev-ota`/`esp32dev-mqtt-ota` hanya CI sandi contoh publik;
  perangkat trusted LAN; token bukan pengganti TLS.
- Hardware/enclosure OpenSCAD; toolchain arduino-cli `sketch.yaml` +
  PlatformIO `platformio.ini`.
- Tes kontrak membaca berkas spesifik; repo hygiene; CI
  `.github/workflows/ci.yml` (proposal-guard + build PlatformIO + kompilasi
  arduino-cli + native + repo; `p > 90.0`; CODEOWNERS, SECURITY, templates).
- Codemap ini mencakup **kode/config inti saja**; `tests/**`, `docs/**`,
  semua `*.md` (termasuk root), gambar, dan artefak build **dikecualikan** dari
  pelacakan hash, tetapi sengaja disebut sebagai sumber kebenaran.
- State `.slim/codemap.json`; `.slim/` tidak mempengaruhi build; `.github`
  tidak dilacak oleh codemap.mjs (direktori tersembunyi) tetapi dirujuk manual
  di sini; `ci.yml` guard == `tests/repo/proposal.test.js`.
- Skrip sumber `scripts/codemap.mjs` milik skill `codemap` (relatif ke
  direktori dasar skill, BUKAN `scripts/` di akar repo ini); `changes` hanya
  membaca, `update` menulis state — lane ini tidak menjalankan `update`.

## Directory Map

| Directory | Responsibility | Link |
|-----------|----------------|------|
| `firmware/` | Firmware ESP32 FLOODALERT | [View Map](firmware/codemap.md) |
| `firmware/FLOODALERT/` | Inti firmware ESP32: sketch + logic murni + web UI + MQTT + build | [View Map](firmware/FLOODALERT/codemap.md) |
| `hardware/` | Perangkat keras fisik | [View Map](hardware/codemap.md) |
| `hardware/enclosure/` | Enclosure OpenSCAD parametrik + params.csv | [View Map](hardware/enclosure/codemap.md) |
| `tests/` | Kontrak repo + unit native host (dikecualikan dari codemap) | — |
| `docs/` | Dokumentasi, kalibrasi, quality bar, riset prior art (dikecualikan) | — |
| `dashboard/` | Aplikasi web React/Vite/TypeScript terpisah (demo default; mode live butuh firmware `FLOODALERT_MODE_4LEVEL`); peta struktur di `dashboard/README.md` | — |
| `.github/workflows/ci.yml` | CI: proposal-guard + tiga build + native + repo | — |
| `.github/` | CODEOWNERS, SECURITY, templates, dependabot | — |

## Root Assets

| File | Peran |
|------|-------|
| `AGENTS.md` | Instruksi agen + sumber kebenaran + batasan desain + perintah verifikasi |
| `proposal_FLOODALERT_Kelompok_2.md` | Dokumen proposal Ujian Praktik (format heading/tabel dijaga tes) |
| `CHANGELOG.md` | Riwayat perubahan (dikecualikan hygiene + codemap) |
| `.github/SECURITY.md` | Kebijakan keamanan (di `.github/`, dikecualikan hygiene + codemap) |
| `LICENSE` | Lisensi |
| `README.md` | README akar |
| `.gitignore` | Pengecualian build/secrets/`public_key.h`/STL (dilacak codemap) |
| `codemap.md` | Peta kode ini |
