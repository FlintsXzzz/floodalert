# hardware/

## Responsibility
Lapisan perangkat keras fisik perangkat FLOODALERT. Saat ini berisi satu folder
`hardware/enclosure/` untuk enclosure (kotak) tercetak 3D parametrik; tidak ada
firmware di sini. PCB/sensor tidak disimpan sebagai berkas di folder ini.

## Design
Enclosure memakai OpenSCAD parametrik di `hardware/enclosure/floodalert_case.scad`
(modul `case()` + `lid()`, satuan mm) dengan `params.csv` sebagai lembar kerja
pengukuran. `*.stl` sengaja tidak disimpan. Ukuran komponen nyata diisi di
`params.csv` (kolom `nilai_terukur`) lalu disalin ke variabel `.scad`.

## Flow
Ukur komponen (ESP32 DevKit, LCD 2004, LED, buzzer, kabel sensor, wadah air) →
`params.csv` → `floodalert_case.scad` → OpenSCAD render → ekspor STL (tidak
di-commit) → cetak 3D. Gate sebelum cetak/sebelum merangkai perangkat keras ada
di `AGENTS.md` + `README.md` enclosure + `docs/calibration.md`: verifikasi LCD
dari foto bagian belakang (LCD paralel 16 pin = hentikan/redesign, jangan varian
firmware kedua); SDA/SCL ≤3,6 V dengan pull-up; satu sumber 5 V teratur; jangan
paralelkan keluaran konverter; jangan 5 V ke pin 3V3; jangan lebih dari satu
jalur daya USB/5 V/3V3; semua V/I/R/P dan ambang dari pengukuran nyata.

## Integration
Pinout yang harus cocok dengan firmware (`firmware/FLOODALERT/`): sensor
konduktivitas GPIO34 (ADC1, input-only, ≤3,3 V); LED merah GPIO26 + 220 Ω;
LED hijau GPIO27 + 220 Ω; buzzer GPIO25; LCD I2C GPIO21/GPIO22 (0x27/0x3F).
Mode 4-level: elektroda L1–L4 ke pin profil `pin_profile.h` (default GPIO32/33/34/35, MiniKit GPIO25/18/27/32) sebagai input digital
(≤3,3 V di pin; LED level + buzzer digerakkan papan transistor, bukan ESP32 —
rincian `docs/calibration.md` §7).
ESP32 DevKit ditampung di `case()`; bukaan LCD/LED/buzzer di `lid()`; kabel
sensor via gland; wadah air transparan hanya penanda. Sumber kebenaran desain:
`AGENTS.md`, `hardware/enclosure/README.md`, `docs/calibration.md`.

## Directory Map

| Directory | Responsibility | Link |
|-----------|----------------|------|
| `hardware/enclosure/` | Enclosure OpenSCAD parametrik + params.csv | [View Map](enclosure/codemap.md) |
