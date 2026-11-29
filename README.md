# FLOODALERT — Kelompok 2

Proposal Ujian Praktik Fisika Kelas XII SMAN Cahaya Madani Banten Boarding School, Tahun Ajaran 2026/2027.

FLOODALERT adalah alat peraga peringatan ketinggian air berbasis sensor konduktivitas, ESP32, LCD 2004 (20×4), dan INA219. Ketika air menyentuh sensor, LED merah dan buzzer aktif serta LCD menampilkan `AIR TINGGI!`; jika tidak, LED hijau menyala dan LCD menampilkan `STATUS: AMAN`. Sistem hanya memiliki **satu tingkat peringatan** dengan dua nilai ambang (`SENSOR_ON`/`SENSOR_OFF`) sebagai histeresis — bukan alarm multi-level dan bukan pengukur ketinggian air kontinu.

## Isi repositori

| File | Keterangan |
| ---- | ---------- |
| `proposal_FLOODALERT_Kelompok_2.md` | Proposal lengkap (BAB I–V + lampiran format data) |
| `firmware/FLOODALERT/` | Sketch ESP32, `logic.h`, empat env PlatformIO, `secrets.example.h` |
| `tests/native/` | 11 tes Unity untuk fungsi murni `fa*` (`platform = native`) |
| `tests/repo/` | 24 tes Node untuk kontrak firmware, MQTT, kebersihan, dan proposal |
| `hardware/enclosure/` | Kotak parametrik OpenSCAD + `params.csv` (STL tidak disimpan) |
| `.github/workflows/ci.yml` | Guard proposal, compile, empat env PIO, dan kedua suite tes |
| `docs/QUALITY-BAR.md` | Enam perintah verifikasi dan definisi selesai |
| `docs/calibration.md` | Prosedur kalibrasi LCD, ambang, buzzer, dan INA219 |
| `Juknis.pdf`, `Pembagian.pdf` | Petunjuk teknis dan data pembagian kelompok |
| `LICENSE` | MIT untuk kode, CC BY 4.0 untuk proposal |

## Perangkat keras

- ESP32 DevKit: GPIO34 = sinyal sensor (ADC1, input-only, maks 3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = I²C LCD dan INA219.
- INA219 CJMCU-219 high-side pada jalur 5 V, shunt 0,1 Ω, kalibrasi 32 V/2 A, alamat 0x40. Mengukur V/I/P dan mengintegrasikan energi Wh; bila modul absen, daya terbaca nol dengan pesan di Serial dan pembacaan multimeter dicatat manual.
- Buzzer modul 3 kaki 3,3 V langsung; jika arus melebihi kemampuan pin, pakai transistor NPN + resistor basis dan dioda flyback untuk beban induktif.
- LCD wajib diverifikasi dulu: I²C (alamat umum 0x27/0x3F) atau paralel 16 pin. Pull-up 5 V pada SDA/SCL harus diturunkan ke ≤3,6 V sebelum disambung ke ESP32.
- Satu sumber 5 V teratur saja. Jangan menggabungkan dua keluaran konverter, jangan memberi 5 V ke pin 3V3. Saat mengukur, kabel USB pemrograman diputus.
- Kotak elektronik dipisahkan dari wadah air; lihat `hardware/enclosure/README.md`.

## Perintah build dan tes

```
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT
pio run -d firmware/FLOODALERT -e esp32dev
pio run -d firmware/FLOODALERT -e esp32dev-mqtt
pio run -d firmware/FLOODALERT -e esp32dev-ota
pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota
pio test -d tests/native -e native
node --test tests/repo/*.test.js
```

Jalankan env PlatformIO **berurutan** untuk menghindari race build directory pada mount WSL. Versi terkunci: Arduino CLI 1.6.0, core ESP32 3.3.12, PlatformIO 6.2.0. `sketch.yaml` memakai profil bernama `floodalert` tanpa `default_profile`, sehingga perintah `--fqbn` di atas tetap berfungsi. Lima library yang dipakai sketch dipasang eksplisit di CI (`Adafruit GFX Library` 1.13.0, `Adafruit BusIO` 1.17.4, `Adafruit INA219` 1.2.3, `LiquidCrystal I2C` 1.1.2, `PubSubClient` 2.8); PlatformIO memakai `LiquidCrystal_I2C` 1.1.4.

Env `esp32dev-ota` dan `esp32dev-mqtt-ota` **hanya untuk verifikasi CI** dan memakai kata sandi OTA contoh yang publik. Jangan flash keduanya ke perangkat nyata; build firmware sendiri dengan `FLOODALERT_OTA_PASS` privat.

Hasil verifikasi 2026-11-27: guard proposal lolos; arduino-cli 1.009.692 B flash (77%) / 61.400 B RAM (18%); PIO `esp32dev` 996.992 B (76,1%) / 61.384 B, `esp32dev-mqtt` 1.001.432 B (76,4%) / 63.248 B, `esp32dev-ota` 1.017.631 B (77,6%) / 63.880 B, `esp32dev-mqtt-ota` 1.022.007 B (78,0%) / 65.744 B; tes native 11/11 dan repo 22/22.

Hasil verifikasi 2026-11-29 setelah perbaikan audit: guard proposal lolos; arduino-cli 1.010.960 B flash (77%) / 61.424 B RAM (18%); PIO `esp32dev` 998.248 B (76,2%), `esp32dev-mqtt` 1.002.660 B (76,5%), `esp32dev-ota` 1.018.879 B (77,7%), `esp32dev-mqtt-ota` 1.023.239 B (78,1%) — semua di bawah batas 90%; tes native 14/14 dan repo 24/24. Gerbang perangkat keras tetap memerlukan bukti fisik manual.

## Dashboard dan API

Perangkat tersedia di `http://floodalert.local` (mDNS, fallback AP `FLOODALERT-XXXX` setelah 20 s). Halaman `/chart` menampilkan riwayat daya/energi tanpa memakai CDN.

| Endpoint | Akses | Fungsi |
| -------- | ----- | ------ |
| `GET /` | Publik | Dashboard status dan kontrol mode |
| `GET /api/status` | Publik | 23 kunci status sensor (termasuk `sensor_fault`), alarm, INA219, WiFi, mode |
| `GET /api/config` | Baca bertoken, tulis bertoken | Delay 5–200 s, `sensor_on`/`sensor_off`, mode |
| `GET /api/override?mode=auto\|silent\|test` | Bertoken | Mode AUTO / senyap / uji |
| `GET /api/history` | Publik | Riwayat 60 sampel JSON (`t,mw,wet`) |
| `GET /api/export` | Publik | Riwayat CSV |
| `GET /chart` | Publik | Grafik dan kontrol konfigurasi |

Token dashboard berasal dari `FLOODALERT_TOKEN` di `firmware/FLOODALERT/secrets.h` (git-ignored; salin dari `secrets.example.h`), atau 12 digit heksadesimal dari `ESP.getEfuseMac()` yang dicetak ke Serial. Enrol sekali dengan `curl -d t=<token> http://floodalert.local/` (POST; token di badan request, bukan URL) untuk mendapat cookie `floodalert_auth`. `/api/override` dan tulis `/api/config` dibatasi satu aksi per 300 ms.

## Opsi kompilasi

- `FLOODALERT_ENABLE_MQTT`: aktifkan MQTT + discovery Home Assistant (9 entitas) dengan broker dari `FLOODALERT_BROKER`. Default mati; tidak ada kode MQTT di build dasar.
- `FLOODALERT_OTA_PASS`: kata sandi OTA minimal 8 karakter; OTA hanya aktif bila ditentukan, listen di `floodalert.local:8266`. Kata sandi ini **tidak** boleh sama dengan token dashboard.
- `FLOODALERT_SENSOR_INVERT`: balik logika sensor bila modul terbaca terbalik.

## Status dan batasan

Proposal masih berisi placeholder `[Isi]` untuk NIS dan data hasil pengujian. Nilai ambang sensor **harus ditentukan dari kalibrasi**, bukan dari contoh `batasAir = 1500`. Hasil pengukuran final, foto dokumentasi, dan uji perangkat keras nyata belum dilakukan — compile yang lolos bukan bukti fisik. Jaringan dipercaya (trusted LAN); token tidak menggantikan TLS.

## Lisensi

Kode di bawah MIT; proposal dan dokumen di bawah CC BY 4.0. Lihat `LICENSE`.

## LCD 2004 (20×4) dan pembaruan 2026-11-29

LCD yang dipakai adalah modul 2004 (20 kolom × 4 baris) dengan backpack I²C pada SDA GPIO21 / SCL GPIO22. Firmware memakai `LiquidCrystal_I2C(lcdAddr, 20, 4)` dan buffer 21 karakter per baris.

| Baris | Isi |
|---|---|
| 0 | `FLOODALERT SYSTEM` |
| 1 | `STATUS: AMAN`, `AIR TINGGI!`, atau `SENSOR?` |
| 2 | `ADC:<raw>  V:<volt>` |
| 3 | `INA:<V>V <mA>mA` atau `INA: TIDAK ADA` |

Alamat LCD dipindai otomatis (0x27 lalu 0x3F) dan hasilnya dicetak di Serial Monitor; INA219 pada 0x40 tidak ikut dipilih sebagai LCD. Jika pemindaian gagal, firmware melaporkan `LCD I2C tidak terdeteksi` dengan jelas.

Keamanan web: header `Cookie`, `Origin`, dan `Host` diregistrasi sebelum `server.begin()`; validasi Origin bersifat eksak; perubahan konfigurasi dan override hanya diterima melalui POST; LED hijau tidak menyala sebelum sensor tervalidasi.

Status alamat LCD, tegangan SDA/SCL ≤3,6 V, kalibrasi sensor, dan dimensi enclosure **masih menunggu bukti fisik** — lihat `docs/QUALITY-BAR.md`.
