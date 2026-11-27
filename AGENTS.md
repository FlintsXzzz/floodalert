# AGENTS.md — FLOODALERT

## Apa repositori ini

Bukan codebase: tidak ada build, test, atau lint. Deliverable utama adalah `proposal_FLOODALERT_Kelompok_2.md`, proposal Ujian Praktik Fisika Kelompok 2 (SMAN CMBBS, 2026/2027) untuk alat peraga peringatan ketinggian air. Repo ini disalin dari struktur proyek SMARTLUX, tetapi isinya sudah untuk FLOODALERT.

## Aturan editing

- Edit proposal dalam bahasa Indonesia; pertahankan format heading dan tabel yang ada.
- Placeholder `[Isi]` dan `[TEMPAT LOGO RESMI SEKOLAH]` sengaja dikosongkan sampai kelompok mengisinya — jangan diisi otomatis.
- Jangan menambah fitur firmware, enclosure, atau IoT: lingkupnya adalah proposal saja.
- Tidak ada perintah build/test yang valid di sini. Verifikasi dilakukan dengan membaca struktur dokumen (heading, tabel, placeholder).

## Keputusan desain yang mengikat

- ESP32 DevKit: GPIO34 = sensor air (ADC1, input-only, ≤3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = LCD I²C.
- LED merah + buzzer aktif hanya ketika air melewati ambang; LED hijau saat normal. LCD menampilkan `STATUS: AMAN` / `AIR TINGGI!`.
- Satu tingkat peringatan saja. Histeresis memakai `SENSOR_ON` dan `SENSOR_OFF` (selisih 10–20%) untuk mencegah kedipan; jangan menambah level WARNING/DANGER.
- LCD wajib, I²C menjadi default, tetapi jenisnya harus diverifikasi dari foto bagian belakang LCD sebelum merangkai. Waspadai pull-up 5 V pada SDA/SCL (batas GPIO ≈3,6 V).
- Gunakan satu sumber 5 V teratur; jangan paralelkan keluaran konverter, jangan masukkan 5 V ke 3V3, dan jangan pakai lebih dari satu jalur daya USB/5 V/3V3 secara bersamaan.
- Setiap nilai ambang dan besaran V/I/R/P harus berasal dari pengukuran nyata; contoh `batasAir = 1500` bukan nilai final.
