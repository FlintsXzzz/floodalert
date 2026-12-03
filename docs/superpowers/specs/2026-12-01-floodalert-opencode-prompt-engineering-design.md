# Desain: peningkatan prompt OpenCode FLOODALERT minimal

## Tujuan

Menerapkan alur kerja OpenCode yang verification-first dan constraint-locked tanpa melemahkan kontrak proposal, firmware, tes, dokumentasi, atau keamanan fisik.

## Keputusan yang disetujui

- Pendekatan minimal test-safe upgrade dipilih.
- Tidak mengganti `AGENTS.md` bahasa Indonesia dengan drop-in bahasa Inggris.
- Tidak mengubah firmware, pin, ambang, nilai NVS, API, MQTT, OTA, atau kontrak tes.
- `AGENTS.md` tetap sumber aturan permanen; `docs/QUALITY-BAR.md` tetap definisi selesai; `docs/QUALITY-BAR.md` tidak diubah.
- Perintah verifikasi tetap enam perintah di `docs/QUALITY-BAR.md`; proposal-guard menjalankan blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`, bukan perintah baru.
- PlatformIO env dibangun sequential satu per satu; Arduino CLI dan PlatformIO memakai library LCD berbeda; hardware gate tetap pending tanpa bukti pengukuran fisik.
- `/api/config` dan `/api/override` POST-only, Origin dicek exact scheme+authority bila Origin dikirim, non-Origin request untuk non-browser/curl tidak dibuat aman berlebihan, dan `ACTION_GATE_MS = 300UL`.
- Prioritas LCD memakai istilah repo `alarm air > sensor rusak > monitor > info > splash/boot`, bukan `ready`.

## Batas kerja

### AGENTS.md

- Pertahankan semua string yang dikunci tes, termasuk `20 kunci`, `7 entitas`, `sensor_on`, `sensor_off`, `delay_s`, `mode`, `foto bagian belakang LCD`, `3,6 V`, `satu sumber 5 V`, `/build-floodalert`, placeholder, dan aturan bahasa Indonesia.
- Perbaiki/tambahkan kejelasan POST-only dan Origin tanpa mengaku implementasi baru.
- Tidak menambahkan perintah verifikasi palsu atau perintah di luar `docs/QUALITY-BAR.md`.

### .opencode/command/

- `build-floodalert.md`: alur wajib baca `AGENTS.md`, `docs/QUALITY-BAR.md`, area spesifik; restate; daftar kontrak; minimal diff; verifikasi; output ringkas; tidak menandai hardware gate selesai.
- `audit.md`: audit read-only correctness, maintainability, security, documentation drift, hardware gate; temuan berseverity dengan file:line; remediation order; hardware pending.
- `fix.md`: targeted fix minimal; reproduce; root cause; test contract; verify; before/after; tidak menambah fitur.
- `calibrate.md`: kalibrasi hanya dengan pengukuran nyata; rujuk `docs/calibration.md`; `SENSOR_ON`/`SENSOR_OFF`; histeresis 10–20%; NVS `sensor_on`, `sensor_off`; tidak mengarang angka ambang, V/I/R/P; tidak menyatakan hardware gate lulus tanpa bukti.
- `lcd.md`: LCD 20×4 I²C; `FaLcdState`; `faLcdChooseState`; 20 karakter ASCII; prioritas; `faPadRow`; cache; native tests; tidak memengaruhi alarm.
- `mqtt.md`: compile-time `FLOODALERT_ENABLE_MQTT`; semua kode dalam `#if defined(FLOODALERT_ENABLE_MQTT)`; discovery `homeassistant/<component>/<node>/<id>/config`; tepat 7 entitas; payload_on/off `"true"`/`"false"`; JSON tidak truncated; LWT sebelum CONNECT; broker `192.0.2.10` hanya contoh CI/test, bukan broker nyata; `FLOODALERT_BROKER` tidak placeholder `GANTI_BROKER`; env `esp32dev-mqtt`, `esp32dev-mqtt-ota` sequential dan tidak di-flash jika public password CI.

### Tidak diubah

- `firmware/FLOODALERT/`
- `tests/`
- `docs/QUALITY-BAR.md`
- `docs/lcd-ascii-ui.md`
- `docs/calibration.md`
- `.github/workflows/ci.yml`
- `proposal_FLOODALERT_Kelompok_2.md`
- `firmware/FLOODALERT/secrets.example.h`

## Approaches

1. **Minimal test-safe upgrade (dipilih).** Pertahankan `AGENTS.md`, perkuat wording minimal, tambah perintah spesialis; risiko rendah.
2. Add specialized commands only. Tidak dipilih.
3. Full replacement. Tidak dipilih karena bentrok dengan bahasa Indonesia, test-locked strings, prioritas LCD, dan aturan verifikasi.

## Verifikasi

- `node --test tests/repo/*.test.js` setelah perubahan dokumen/perintah.
- `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`
- `pio run -d firmware/FLOODALERT -e esp32dev`
- `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`
- `pio run -d firmware/FLOODALERT -e esp32dev-ota`
- `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`
- `pio test -d tests/native -e native`
- proposal-guard blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`.
- Tidak mengklaim gate fisik selesai.

## Non-goals

- Tidak membuat level peringatan baru.
- Tidak mengubah ambang atau nilai final.
- Tidak mengubah bahasa dokumentasi menjadi Inggris.
- Tidak menambahkan command kedua untuk fitur yang sama.
- Tidak membuat varian firmware kedua.
