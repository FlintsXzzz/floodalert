# FLOODALERT — Kelompok 2

Proposal Ujian Praktik Fisika Kelas XII SMAN Cahaya Madani Banten Boarding School, Tahun Ajaran 2026/2027.

FLOODALERT adalah alat peraga peringatan ketinggian air berbasis sensor konduktivitas, ESP32, dan LCD 16×2. Ketika air menyentuh sensor, LED merah dan buzzer aktif serta LCD menampilkan `AIR TINGGI!`; jika tidak, LED hijau menyala dan LCD menampilkan `STATUS: AMAN`. Sistem hanya memiliki **satu tingkat peringatan** dengan dua nilai ambang (`SENSOR_ON`/`SENSOR_OFF`) sebagai histeresis — bukan alarm multi-level dan bukan pengukur ketinggian air kontinu.

## Isi repositori

| File | Keterangan |
| ---- | ---------- |
| `proposal_FLOODALERT_Kelompok_2.md` | Proposal lengkap (BAB I–V + lampiran format data) |
| `Juknis.pdf` | Petunjuk teknis ujian praktik |
| `Pembagian.pdf` | Data pembagian kelompok |
| `LICENSE` | MIT untuk kode, CC BY 4.0 untuk proposal |
| `.gitignore` | Pengecualian file build dan rahasia |

## Perangkat keras (ringkas)

- ESP32 DevKit: GPIO34 = sinyal sensor (ADC1, maks 3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = I²C LCD.
- Buzzer modul 3 kaki 3,3 V langsung; jika arus melebihi kemampuan pin, pakai transistor NPN + resistor basis dan dioda flyback untuk beban induktif.
- LCD wajib diverifikasi dulu: I²C (alamat umum 0x27/0x3F) atau paralel 16 pin. Pull-up 5 V pada SDA/SCL harus diturunkan ke ≤3,6 V sebelum disambung ke ESP32.
- Satu sumber 5 V teratur saja. Jangan menggabungkan dua keluaran konverter, jangan memberi 5 V ke pin 3V3.

## Status

Proposal ini masih berisi placeholder `[Isi]` untuk NIS dan data hasil pengujian. Nilai ambang sensor **harus ditentukan dari kalibrasi**, bukan dari contoh `batasAir = 1500`. Hasil pengukuran final dan foto dokumentasi belum diisi.

## Lisensi

Kode di bawah MIT; proposal dan dokumen di bawah CC BY 4.0. Lihat `LICENSE`.
