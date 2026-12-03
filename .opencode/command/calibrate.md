---
description: Kalibrasi sensor FLOODALERT dengan data pengukuran nyata
---

Kalibrasi sensor air FLOODALERT.

Kendala:
- Ikuti prosedur di `docs/calibration.md`.
- Ambang `SENSOR_ON`/`SENSOR_OFF` berasal dari pengukuran nyata, bukan nilai contoh; nilai contoh `SENSOR_ON_EXAMPLE` bukan nilai final.
- Histeresis `SENSOR_ON`/`SENSOR_OFF` 10–20% dari `SENSOR_ON`.
- Simpan ambang di NVS kunci `sensor_on` dan `sensor_off` (plus `delay_s`, `mode`); tidak ada nilai ambang terakhir yang dikarang.
- Setiap nilai V/I/R/P dan ambang harus berasal dari pengukuran nyata.
- Jangan mengubah default firmware ambang tanpa permintaan eksplisit + verifikasi penuh.
- Jangan menandai hardware gate kalibrasi selesai tanpa bukti pengukuran nyata; sisanya tetap PENDING.

Keluaran:
- Data pengukuran dan kondisi pengukuran
- `SENSOR_ON`/`SENSOR_OFF` terpilih + hitung histeresis
- Status hardware gate kalibrasi (lulus/PENDING) + bukti
