# ADR-0002 — Mode 4-level di balik flag build; mode 1-level tetap default

## Konteks

ADR-0001 mempertahankan model satu tingkat dan menyatakan migrasi 4-level
memerlukan persetujuan eksplisit pemilik yang baru. Pada 5 Desember 2026 pemilik
menyetujui Fase 1 migrasi (master prompt remediasi, Fase 0–3) dan mengonfirmasi
rangkaian transistor papan indikator berdiri sendiri: elektroda → transistor →
LED (+ buzzer) menyala tanpa ESP32. Peran ESP32 pada mode 4-level adalah
**membaca** empat level lalu menampilkannya di LCD, web/API, dan MQTT.

## Keputusan

1. **Dua mode, satu firmware.** Mode 1-level (ADC GPIO34, ambang + histeresis
   `SENSOR_ON`/`SENSOR_OFF`, kontrak `/api/status` 20 kunci) tetap menjadi
   **default**. Mode 4-level aktif hanya dengan flag build
   `FLOODALERT_MODE_4LEVEL` (diteruskan per-build, bukan env PlatformIO baru).
2. **ESP32 tidak mengendalikan LED level maupun buzzer pada mode 4-level.**
   Keempat LED dan buzzer digerakkan rangkaian transistor di papan indikator.
   Firmware hanya membaca pin level sesuai profil di `pin_profile.h` (default
   GPIO32/33/34/35; MiniKit GPIO25/18/27/32) sebagai input digital.
3. **Kontrak status mode 4-level** menambah kunci dashboard
   (`water_level`, `sensors.level_1..4`, `device_id`, `online`, `status`,
   `timestamp`, `wifi`, `firmware`, `ip`) pada builder yang sama. Kunci lama
   tetap ada pada kedua mode.
4. ADR-0001 **diperbarui sebagian**: larangan "tidak ada level tambahan" hanya
   berlaku untuk mode default. Alternatif B ADR-0001 dijalankan dalam bentuk
   gated ini, bukan penggantian total.

## Yang masih menunggu pengukuran (bukan keputusan desain)

Titik sadap sinyal (asumsi: kolektor transistor, aktif-LOW, `invert=true`),
tegangan catu rangkaian transistor, tegangan kolektor kering/basah, polaritas
tiap input, sambungan COM, resistor pull eksternal GPIO34/35, dan tegangan
SDA/SCL. Semuanya disimpan sebagai konstanta dengan komentar `// VERIFIKASI:`
dan prosedur pengukurannya di `docs/calibration.md` §7. Tidak ada nilai karangan
yang diperlakukan sebagai hasil pengukuran.

## Konsekuensi

- Kontrak `/api/status` berubah bentuk tekstual: `EXPECTED_KEYS` pada
  `tests/repo/firmware.test.js` mencakup gabungan kedua mode; dokumentasi
  menyebut jumlah kunci per mode.
- Workstream paralel `2026-12-05-implicit-state-machines` mengunci "tidak ada
  kunci baru" untuk jalurnya sendiri; penggabungan kedua jalur harus
  merekonsiliasi ADR ini secara eksplisit.
- Hardware gate mode 4-level (continuity kabel, tegangan kolektor ≤3,3 V di
  GPIO atau memakai pembagi tegangan, SDA/SCL ≤3,6 V) wajib lulus dengan
  pengukuran nyata sebelum klaim fisik apa pun.
