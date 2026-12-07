# Changelog

Semua perubahan penting pada FLOODALERT dicatat di sini.
Format mengikuti [Keep a Changelog](https://keepachangelog.com/id/1.1.0/),
dan proyek memakai [Semantic Versioning](https://semver.org/lang/id/).

## [Unreleased]

### Diubah
- Enrolmen token menolak `?plain=` dari query: hanya badan POST `text/plain` dengan tepat satu argumen `plain` yang diterima (`faEnrollBodyOnly`); `collectHeaders` mendaftarkan empat header termasuk `Content-Length`.
- CI membangun mode 4-level di kedua toolchain (PlatformIO dan arduino-cli) dengan plafon flash 90%.
- Mode 4-level opsional di balik flag build `FLOODALERT_MODE_4LEVEL` (ADR-0002): baca GPIO32–35 via `logic4.h` (debounce 3×50 ms, deteksi celah sebagai fault, layar LCD level + bilah `[##--]`), tambah 15 kunci dashboard pada `/api/status` (gabungan 35 kunci). Mode default tetap satu tingkat 20 kunci; ESP32 tidak men-drive LED level/buzzer pada mode 4-level (milik hardware papan). Polaritas/titik sadap masih `// VERIFIKASI:` sampai pengukuran `docs/calibration.md` §7.
- Migrasi LCD 16×2 → 2004 (20×4) pada firmware (konstruktor, empat baris, buffer 21 karakter), dokumentasi, enclosure, dan proposal.
- Registrasi header HTTP sebelum `server.begin()`; validasi Origin eksak via `faOriginAllowed()`; penulisan konfigurasi/override hanya POST.
- Startup aman: LED hijau LOW sampai sensor divalidasi.
- INA219 dan seluruh telemetri daya/energi dihapus dari firmware, riwayat, ekspor CSV, dashboard, dan katalog MQTT. `/api/status` turun ke 20 kunci, discovery Home Assistant menjadi 7 entitas, riwayat menjadi `t,raw,v,wet`, dan baris keempat LCD menampilkan mode aktif.
- Pemindaian I²C mencetak alamat terdeteksi ke Serial Monitor.
- Tes native ditambah untuk `faOriginAllowed()` dan `faPadRow()` (16 tes total).
- Antarmuka LCD 20×4 menjadi bertahap: splash `FLOODALERT`, animasi spinner non-blocking, diagnostik I²C nyata, inisialisasi sensor dengan hitungan sub-sampel, layar ready, monitor, alarm `!!! WATER ALERT !!!`, dan layar `!! SENSOR FAULT !!`. State machine murni `FaLcdState` dipilih lewat `faLcdChooseState()` berbasis `millis()`; alarm selalu mendahului layar dekoratif dan LCD tidak pernah memutuskan alarm. Cache baris menulis ulang hanya baris yang berubah.
- Startup LCD menjadi lima layar berurutan: power on (~1 s), logo ASCII (~1 s), initialization dengan bilah progres empat tonggak nyata (~1 s), hardware check (~1,1 s), dan system ready (~0,6 s). Sensor yang gagal validasi menampilkan layar fault, bukan ready; alarm air tetap mendahului semua layar.
- Pustaka seni ASCII 20×4 ditambahkan di `logic.h` (`faLcdArtRow()`: wordmark, wave, radar, loading, sensor, warning, fault, emergency). Semua frame ASCII dan diuji panjangnya tepat 20 karakter.
- Durasi startup dapat dipersingkat 8× dengan `-DFLOODALERT_BOOT_FAST` atau dilewati dengan `-DFLOODALERT_BOOT_SKIP` tanpa mengubah pemeriksaan sensor dan alarm.
- CI tidak lagi memasang `Adafruit INA219@1.2.3`; guard proposal yang melarang INA219 dipertahankan.
- Tes native menjadi 20 kasus (geometri seni ASCII dan bilah progres) dan tes repo menjadi 64 kasus (lima layar boot, progres nyata, flag skip/fast, dan kontrak CI).

### Tidak diubah
- Batas alarm tunggal, histeresis 10–20%, pin map, 20 kunci status, dan batas PROGMEM.
- Hardware gate tetap PENDING; tidak ada pengukuran fisik yang diklaim selesai.

### Fixed

- Sensor gagal-silent: pembacaan yang menempel pada rail ADC kini ditandai
  `sensor_fault` dan ditampilkan `SENSOR?` pada LCD dan dashboard, bukan `AMAN`.
  Buzzer tetap hanya berbunyi saat bahaya.
- Konversi ADC memakai rentang ≈150–3100 mV (`ADC_11db`) alih-alih 0–3300 mV;
  ambang tetap nilai ADC mentah hasil kalibrasi.
- Lima sub-sampel ADC diambil setiap 5 ms lewat `millis()` (tanpa `delay()` di
  `loop()`) sebelum median, menekan gangguan jaringan lebih baik.
- Enrolmen token hanya lewat POST dengan badan `text/plain` (`curl -H "Content-Type: text/plain" --data '<token>' http://floodalert.local/`)
  dengan header `Referrer-Policy: no-referrer`, sehingga token tidak bocor lewat
  URL/riwayat peramban.
- `persistState()` hanya menulis kunci NVS yang berubah (dirty check).

- Peringatan bahaya tetap dihitung dari ambang meski pembacaan jenuh; keadaan
  gangguan hanya menekan indikasi `AMAN`, tidak mematikan buzzer.
- Riwayat `/chart` kini ikut menampilkan `SENSOR?`; payload MQTT tidak lagi
  mengulang kunci `sensor_fault`.

`/api/status` kini memancarkan 23 kunci (ditambah `sensor_fault`); 14 tes Unity
dan 24 tes repo mengunci kontrak baru ini.

## [0.2.0] - 2026-11-27

Keselarasan penuh: proposal, firmware, tes, CI, enclosure, dan dokumentasi kini
sejalan. Semua angka di bawah berasal dari perintah verifikasi yang dijalankan
pada 2026-11-27; kompilasi lolos bukan bukti fisik (lihat gate perangkat keras).

### Added

- Firmware ESP32 (`firmware/FLOODALERT/`): logika murni `fa*` di `logic.h`,
  LCD 16×2 I²C (0x27/0x3F) dengan deteksi keberadaan modul, indikator merah/
  hijau, buzzer, pembacaan sensor GPIO34 dengan histeresis 10–20%, dan INA219
  high-side (0x40, shunt 0,1 Ω, 32 V/2 A) untuk V/I/P dan energi Wh.
- Dashboard lokal di `http://floodalert.local` dengan 23 kunci `/api/status`,
  `/api/config`, `/api/override`, `/api/history`, `/api/export`, dan `/chart`.
  Riwayat 60 sampel dan NVS menyimpan ambang, delay, mode, dan energi.
- MQTT + Home Assistant discovery (9 entitas, retained) sebagai opsi kompilasi
  `FLOODALERT_ENABLE_MQTT`; LWT dipasang sebelum CONNECT.
- OTA opt-in di `floodalert.local:8266` hanya dengan `FLOODALERT_OTA_PASS`
  minimal 8 karakter; kata sandi OTA terpisah dari token dashboard.
- Kotak parametrik OpenSCAD `hardware/enclosure/` beserta `params.csv` dan
  panduan pencetakan. STL sengaja tidak disimpan.
- 11 tes Unity (`tests/native/`) dan 22 tes repo (`tests/repo/`);
  `docs/calibration.md` berisi prosedur kalibrasi LCD, ambang, buzzer, INA219.

### Security

- `/api/override` dan tulis `/api/config` memerlukan cookie `floodalert_auth`;
  token dari `FLOODALERT_TOKEN` atau 12 digit heksadesimal efuse MAC, dengan
  pembatasan satu aksi per 300 ms setelah validasi argumen.
- Seluruh halaman memakai CSP `default-src 'none'` dan `nosniff`; perangkat
  ditujukan untuk trusted LAN, bukan internet publik. Kata sandi OTA tidak
  boleh memakai token dashboard.

### Changed

- Proposal disinkronkan: INA219 masuk spesifikasi komponen, diagram blok, tabel
  pin, perakitan, prosedur Uji F, K3, dan Lampiran 3. RAB tetap Rp193.000 /
  Rp228.000 dan satu tingkat peringatan tetap dipertahankan.
- Verifikasi: guard proposal lolos; arduino-cli 1.009.692 B flash (77%) /
  61.400 B RAM (18%); PlatformIO `esp32dev` 996.992 B (76,1%) / 61.384 B,
  `esp32dev-mqtt` 1.001.432 B (76,4%) / 63.248 B, `esp32dev-ota` 1.017.631 B
  (77,6%) / 63.880 B, `esp32dev-mqtt-ota` 1.022.007 B (78,0%) / 65.744 B;
  tes native 11/11, tes repo 22/22.

## [0.1.0] - 2026-11-27

Rilis pertama: proposal Ujian Praktik Fisika Kelompok 2 lengkap dengan
struktur BAB I–V, format data pengujian, dan infrastruktur repositori.

### Added

- Proposal `proposal_FLOODALERT_Kelompok_2.md`: latar belakang, landasan teori
  (Hukum Ohm, konduktivitas air, ADC ESP32, LED, buzzer, LCD), metode rancang
  bangun, jadwal 27 November–7 Desember 2026, RAB, dan K3.
- Indikator LED merah/hijau + buzzer dengan satu tingkat peringatan. Histeresis
  memakai `SENSOR_ON`/`SENSOR_OFF` (selisih 10–20%) agar tidak berkedip di batas.
- LCD 16×2 sebagai penampil status (`STATUS: AMAN` / `AIR TINGGI!`), dengan
  GPIO21 (SDA) dan GPIO22 (SCL) sebagai default I²C. Jenis LCD dan tegangan
  pull-up wajib diverifikasi sebelum merangkai.
- BAB IV berisi template hasil pengujian fungsional dan data kuantitatif
  V/I/R/P; BAB V berisi kesimpulan sementara yang masih menunggu data nyata.
- Empat lampiran format data: kalibrasi sensor, uji fungsi dan waktu respons,
  pengukuran besaran listrik, serta dokumentasi foto.
- Infrastruktur repositori: `LICENSE`, `.gitignore`, `.github/SECURITY.md`,
  template issue dan PR, `CODEOWNERS`, `dependabot.yml`, dan workflow CI yang
  memeriksa struktur proposal pada setiap push dan pull request.

### Security

- Repositori ini berisi dokumen, bukan firmware atau layanan; tidak ada
  kredensial WiFi, token, atau kunci yang seharusnya masuk ke sini.
- `Pembagian.pdf` berisi data kelompok dan sengaja disalin dari repositori
  SMARTLUX yang sudah publik. Hapus berkas ini bila data tersebut tidak ingin
  dipublikasikan.
- Pelaporan kerentanan memakai GitHub private vulnerability reporting, bukan
  Issue publik. Lihat `.github/SECURITY.md`.

[Unreleased]: https://github.com/FlintsXzzz/floodalert/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/FlintsXzzz/floodalert/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/FlintsXzzz/floodalert/releases/tag/v0.1.0
