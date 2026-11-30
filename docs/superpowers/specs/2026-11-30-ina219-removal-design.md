# Desain singkat: menghapus INA219 dari firmware FLOODALERT

## Intent

Spesifikasi yang diperbarui pada 2026-11-30 menghapus INA219 dari daftar
komponen, RAB, diagram blok, prosedur kalibrasi, dan proposal. Pengukuran
tegangan, arus, daya, dan energi sekarang dilakukan manual dengan multimeter
dan dicatat di Lampiran 3. Firmware masih membawa telemetri INA219 sehingga
bertentangan dengan spesifikasi. Tujuannya menyelaraskan firmware, tes, dan
dokumentasi pendukung tanpa mengubah fungsi inti alarm ketinggian air.

## Goals

- Menghapus pustaka `Adafruit_INA219`, alamat `0x40`, pembacaan bus/V/I/P/E,
  serta penyimpanan NVS `e_wh` dari firmware.
- Menghapus `p_mw` dan `e_wh` dari `/api/status`, `power_mw` dan `energy_wh`
  dari discovery MQTT, baris LCD `INA:...`, dan narasi terkait di `web_ui.h`.
- Mempertahankan pendekatan sensor, histeresis, mode, otorisasi, OTA, dan MQTT
  yang sudah ada.
- `/chart` dan `/api/export` tetap ada, tetapi menampilkan riwayat pembacaan
  sensor (ADC, tegangan, status basah/kering) dari data yang sudah dikumpulkan
  firmware; tidak ada pengukuran daya dari firmware.

## Non-goals

- Tidak mengubah perilaku alarm, ambang, atau gate fisik di
  `docs/QUALITY-BAR.md`.
- Tidak mengubah Bab I–V proposal, angka RAB `Rp168.000`/`Rp203.000`, atau
  placeholder `[Isi]`.
- Tidak menghapus riwayat dan ekspor CSV (keputusan pemilik proyek).
- Tidak menyentuh arsip audit bertanggal.

## Constraints

- `logic.h` tetap bebas Arduino dan dapat diuji di host.
- Baris `function` di dalam literal HTML/JS tetap diindentasi satu spasi agar
  `ino2cpp` tidak mengira prototipe C++.
- Enam perintah di `docs/QUALITY-BAR.md` tetap menjadi definisi selesai;
  env PlatformIO dijalankan berurutan.
- Tes repo mengunci kontrak status, kunci NVS, entitas MQTT, dan isi
  `AGENTS.md`; semuanya harus diperbarui bersama firmware.

## Approaches

1. **Hapus telemetri, pertahankan riwayat sensor (dipilih).** `HistSample`
   menyimpan `t_s`, `raw`, `volts`, `wet`. Grafik menampilkan ADC/tegangan dan
   status basah; CSV memakai kolom waktu, ADC, tegangan, status. Risiko:
   mengubah bentuk data riwayat dan beberapa tes, tetapi tidak menghilangkan
   fitur yang sudah ada.
2. **Hapus grafik dan CSV.** Lebih sedikit kode, tetapi menghilangkan fasilitas
   visualisasi yang masih berguna untuk mencatat respons sensor dan bertentangan
   dengan keputusan pemilik proyek.

## Keputusan implementasi

- Enam kunci status dihapus/ditambah: `p_mw`, `e_wh` hilang; `i2c_devices`
  tetap; total 20 kunci (dari 22).
- NVS hanya menyimpan `sensor_on`, `sensor_off`, `delay_s`, `mode`.
- MQTT discovery menyisakan 7 entitas: `alarm`, `wet`, `sensor_raw`,
  `sensor_v`, `led_red`, `led_green`, `buzzer`.
- `faEnergyIncrementWh()` dihapus dari `logic.h` beserta tesnya.
- Baris keempat LCD menampilkan mode aktif, misalnya `MODE:AUTO`.
- `docs/QUALITY-BAR.md`, `AGENTS.md`, README, visualisasi, dan
  `docs/monitor-preview.html` mengikuti kontrak baru.
- `CHANGELOG.md` mendapat catatan perubahan kontrak.

## Builder check

Desain ini berukuran kecil–menengah: satu perubahan menyeluruh pada firmware,
tes, dan dokumentasi. Tidak ada keputusan arsitektur baru; pilihan teknis
mengikuti struktur yang sudah ada.
