# Changelog

Semua perubahan penting pada FLOODALERT dicatat di sini.
Format mengikuti [Keep a Changelog](https://keepachangelog.com/id/1.1.0/),
dan proyek memakai [Semantic Versioning](https://semver.org/lang/id/).

## [Unreleased]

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

[Unreleased]: https://github.com/FlintsXzzz/floodalert/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/FlintsXzzz/floodalert/releases/tag/v0.1.0
