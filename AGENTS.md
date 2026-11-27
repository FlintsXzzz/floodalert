# AGENTS.md — FLOODALERT

## Apa repositori ini

Repo ini menyusun proposal Ujian Praktik Fisika Kelompok 2 (SMAN Cahaya Madani Banten Boarding School, 2026/2027) untuk alat peraga peringatan ketinggian air berbasis sensor konduktivitas, ESP32, dan LCD, dengan nama kerja FLOODALERT. Dokumen utamanya adalah `proposal_FLOODALERT_Kelompok_2.md`.

Repo sedang dibawa menuju kelengkapan penuh setara level industri: susunan kerja berikut adalah urutan wajib untuk semua tugas berikutnya — kontrak, tes logika, firmware, CI, enclosure, dan dokumentasi — dan setiap tahap wajib punya bukti verifikasi yang bisa dijalankan ulang.

Rumpun file yang akan lahir: `firmware/FLOODALERT/`, `tests/native/`, `tests/repo/`, `hardware/enclosure/`, dan `.github/workflows/ci.yml`.

## Aturan Dokumen

- Edit proposal dalam bahasa Indonesia; pertahankan format heading dan tabel yang ada.
- Placeholder `[Isi]` dan `[TEMPAT LOGO RESMI SEKOLAH]` sengaja dikosongkan sampai kelompok mengisinya — jangan diisi otomatis.

## Batasan desain yang mengikat

- Satu tingkat peringatan saja. Status hanya normal atau bahaya; tidak ada level WARNING atau DANGER.
- Histeresi memakai `SENSOR_ON` dan `SENSOR_OFF` dengan selisih sekitar 10–20% dari `SENSOR_ON` untuk mencegah kedipan di batas. Jangan menambah level peringatan.
- ESP32 DevKit: GPIO34 = sensor air (ADC1, input-only, ≤3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = LCD I²C.
- LED merah dan buzzer aktif hanya saat air melewati ambang; LED hijau saat normal. LCD menampilkan `STATUS: AMAN` / `AIR TINGGI!`.
- LCD wajib, I²C menjadi default, tetapi jenisnya harus diverifikasi dari foto bagian belakang LCD sebelum merangkai. Bila yang dipakai LCD paralel 16 pin, itu adalah gate hardware — hentikan dan minta desain ulang, bukan buat varian firmware kedua.
- Tegangan SDA/SCL harus ≤3,6 V (batas GPIO ≈3,6 V) sebelum disambung ke GPIO ESP32; gunakan adapter 3,3 V, lepas pull-up 5 V, atau tambah penggeser level.
- Gunakan satu sumber 5 V teratur; jangan paralelkan keluaran konverter, jangan masukkan 5 V ke 3V3, dan jangan pakai lebih dari satu jalur daya USB/5 V/3V3 secara bersamaan.
- Setiap nilai ambang dan besaran V/I/R/P harus berasal dari pengukuran nyata; contoh `batasAir = 1500` bukan nilai final; ambang ditentukan dari kalibrasi.

## Urutan kerja wajib

1. Kontrak: `AGENTS.md` → `docs/QUALITY-BAR.md` → pintu masuk `/build-floodalert`.
2. Logika tes: `tests/native/` (Unity, `platform = native`).
3. Firmware: `firmware/FLOODALERT/`.
4. CI: `.github/workflows/ci.yml`.
5. Enclosure: `hardware/enclosure/`.
6. Dokumentasi: `README.md`, `CHANGELOG.md`, `docs/calibration.md`, `.github/SECURITY.md`, sinkronisasi proposal.

## Definisi selesai

Sebuah tahap dianggap selesai setelah enam perintah verifikasi lolos (penjelasan lengkap di `docs/QUALITY-BAR.md`):

1. Guard proposal lolos.
2. `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` lolos.
3. Empat build PlatformIO lolos secara sequential: `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, `esp32dev-mqtt-ota`.
4. `pio test -d tests/native -e native` lolos.
5. `node --test tests/repo/*.test.js` lolos.
6. Semua hardware gate lolos.

Catatan: compile yang lolos bukan bukti fisik; hasil hardware wajib melalui gate yang disebutkan di `docs/QUALITY-BAR.md`.

## Referensi

- `docs/QUALITY-BAR.md`: standar verifikasi, kondisi lulus, dan artefak bukti.
- `/build-floodalert`: pintu masuk kerja yang mengikuti `AGENTS.md` lalu `docs/QUALITY-BAR.md`.
