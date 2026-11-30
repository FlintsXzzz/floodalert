# FLOODALERT — Kelompok 2

Proposal Ujian Praktik Fisika Kelas XII SMAN Cahaya Madani Banten Boarding School, Tahun Ajaran 2026/2027.

FLOODALERT adalah alat peraga peringatan ketinggian air berbasis sensor konduktivitas, ESP32, dan LCD 2004 (20×4). Ketika air menyentuh sensor, LED merah dan buzzer aktif serta LCD menampilkan `AIR TINGGI!`; jika tidak, LED hijau menyala dan LCD menampilkan `STATUS: AMAN`. Sistem hanya memiliki **satu tingkat peringatan** dengan dua nilai ambang (`SENSOR_ON`/`SENSOR_OFF`) sebagai histeresis — bukan alarm multi-level dan bukan pengukur ketinggian air kontinu.

## Isi repositori

| File | Keterangan |
| ---- | ---------- |
| `proposal_FLOODALERT_Kelompok_2.md` | Proposal lengkap (BAB I–V + lampiran format data) |
| `firmware/FLOODALERT/` | Sketch ESP32, `logic.h`, empat env PlatformIO, `secrets.example.h` |
| `tests/native/` | 20 tes Unity untuk fungsi murni `fa*` (`platform = native`) |
| `tests/repo/` | 64 tes Node untuk kontrak firmware, MQTT, LCD, kebersihan, dan proposal |
| `hardware/enclosure/` | Kotak parametrik OpenSCAD + `params.csv` (STL tidak disimpan) |
| `.github/workflows/ci.yml` | Guard proposal, compile, empat env PIO, dan kedua suite tes |
| `docs/QUALITY-BAR.md` | Enam perintah verifikasi dan definisi selesai |
| `docs/lcd-ascii-ui.md` | State machine layar LCD, bahasa desain ASCII, dan pengujian tampilan |
| `docs/calibration.md` | Prosedur kalibrasi LCD, ambang, dan buzzer |
| `Juknis.pdf`, `Pembagian.pdf` | Petunjuk teknis dan data pembagian kelompok |
| `LICENSE` | MIT untuk kode, CC BY 4.0 untuk proposal |

## Perangkat keras

- ESP32 DevKit: GPIO34 = sinyal sensor (ADC1, input-only, maks 3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = I²C LCD.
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

Jalankan env PlatformIO **berurutan** untuk menghindari race build directory pada mount WSL. Versi terkunci: Arduino CLI 1.6.0, core ESP32 3.3.12, PlatformIO 6.2.0. `sketch.yaml` memakai profil bernama `floodalert` tanpa `default_profile`, sehingga perintah `--fqbn` di atas tetap berfungsi. Empat library yang dipakai sketch dipasang eksplisit di CI (`Adafruit GFX Library` 1.13.0, `Adafruit BusIO` 1.17.4, `LiquidCrystal I2C` 1.1.2, `PubSubClient` 2.8); PlatformIO memakai `LiquidCrystal_I2C` 1.1.4.

Env `esp32dev-ota` dan `esp32dev-mqtt-ota` **hanya untuk verifikasi CI** dan memakai kata sandi OTA contoh yang publik. Jangan flash keduanya ke perangkat nyata; build firmware sendiri dengan `FLOODALERT_OTA_PASS` privat.

Hasil verifikasi 2026-11-27: guard proposal lolos; arduino-cli 1.009.692 B flash (77%) / 61.400 B RAM (18%); PIO `esp32dev` 996.992 B (76,1%) / 61.384 B, `esp32dev-mqtt` 1.001.432 B (76,4%) / 63.248 B, `esp32dev-ota` 1.017.631 B (77,6%) / 63.880 B, `esp32dev-mqtt-ota` 1.022.007 B (78,0%) / 65.744 B; tes native 11/11 dan repo 22/22.

Hasil verifikasi 2026-11-29 setelah perbaikan audit: guard proposal lolos; arduino-cli 1.010.960 B flash (77%) / 61.424 B RAM (18%); PIO `esp32dev` 998.248 B (76,2%), `esp32dev-mqtt` 1.002.660 B (76,5%), `esp32dev-ota` 1.018.879 B (77,7%), `esp32dev-mqtt-ota` 1.023.239 B (78,1%) — semua di bawah batas 90%; tes native 16/16 dan repo 42/42. Gerbang perangkat keras tetap memerlukan bukti fisik manual.

## Dashboard dan API

Perangkat tersedia di `http://floodalert.local` (mDNS, fallback AP `FLOODALERT-XXXX` setelah 20 s). Halaman `/chart` menampilkan riwayat ADC dan tegangan sensor tanpa memakai CDN.

| Endpoint | Akses | Fungsi |
| -------- | ----- | ------ |
| `GET /` | Publik | Dashboard status dan kontrol mode |
| `GET /api/status` | Publik | 20 kunci status sensor (termasuk `sensor_fault`), alarm, WiFi, mode |
| `GET /api/config` | Baca bertoken, tulis bertoken | Delay 5–200 s, `sensor_on`/`sensor_off`, mode |
| `POST /api/override?mode=auto\|silent\|test` | Bertoken (cookie auth) | Mode AUTO / senyap / uji; GET ditolak dengan 405 |
| `GET /api/history` | Publik | Riwayat 60 sampel JSON (`t,raw,v,wet`) |
| `GET /api/export` | Publik | Riwayat CSV |
| `GET /chart` | Publik | Grafik riwayat ADC dan tegangan sensor |

Token dashboard berasal dari `FLOODALERT_TOKEN` di `firmware/FLOODALERT/secrets.h` (git-ignored; salin dari `secrets.example.h`), atau 12 digit heksadesimal dari `ESP.getEfuseMac()` yang dicetak ke Serial. Enrol sekali dengan `curl -d t=<token> http://floodalert.local/` (POST; token di badan request, bukan URL) untuk mendapat cookie `floodalert_auth`. `/api/override` dan tulis `/api/config` dibatasi satu aksi per 300 ms.

## Opsi kompilasi

- `FLOODALERT_ENABLE_MQTT`: aktifkan MQTT + discovery Home Assistant (7 entitas) dengan broker dari `FLOODALERT_BROKER`. Default mati; tidak ada kode MQTT di build dasar.
- `FLOODALERT_OTA_PASS`: kata sandi OTA minimal 8 karakter; OTA hanya aktif bila ditentukan, listen di `floodalert.local:8266`. Kata sandi ini **tidak** boleh sama dengan token dashboard.
- `FLOODALERT_SENSOR_INVERT`: balik logika sensor bila modul terbaca terbalik.

## Status dan batasan

Proposal masih berisi placeholder `[Isi]` untuk NIS dan data hasil pengujian. Nilai ambang sensor **harus ditentukan dari kalibrasi**, bukan dari contoh `batasAir = 1500`. Hasil pengukuran final, foto dokumentasi, dan uji perangkat keras nyata belum dilakukan — compile yang lolos bukan bukti fisik. Jaringan dipercaya (trusted LAN); token tidak menggantikan TLS.

## Lisensi

Kode di bawah MIT; proposal dan dokumen di bawah CC BY 4.0. Lihat `LICENSE`.

## LCD 2004 (20×4) dan antarmuka ASCII

LCD yang dipakai adalah modul 2004 (20 kolom × 4 baris) dengan backpack I²C pada SDA GPIO21 / SCL GPIO22. Firmware memakai `LiquidCrystal_I2C(lcdAddr, 20, 4)` dan buffer 21 karakter per baris.

LCD menampilkan lima layar startup ASCII bertahap dengan state machine
`FaLcdState`: power on (~1 s) → logo ASCII (~1 s) → initialization dengan
bilah progres dari empat tonggak nyata (~1 s) → hardware check (~1,1 s) →
system ready (~0,6 s), lalu monitoring. Bila sensor gagal validasi, layar
sensor fault menggantikan ready. Alarm air selalu mendahului layar dekoratif.
Setiap baris tepat 20 karakter; hanya baris yang berubah ditulis ulang sehingga
tidak ada kedip. Durasi bisa dipersingkat dengan `-DFLOODALERT_BOOT_FAST` atau
dilewati dengan `-DFLOODALERT_BOOT_SKIP`. Rincian ada di
[`docs/lcd-ascii-ui.md`](docs/lcd-ascii-ui.md).

| Layar | Baris 0 | Baris 1 | Baris 2 | Baris 3 |
|---|---|---|---|---|
| Power on | `FLOODALERT` | `SYSTEM START` | — | — |
| Logo ASCII | lihat blok di bawah | — | — | — |
| Initialization | `FLOODALERT v0.2.0` | `[####..............]` | `INITIALIZING...` | `PLEASE WAIT <spinner>` |
| Hardware check | `HARDWARE CHECK` | `ESP32       : OK` | `LCD 2004    : OK/NO` | `SENSOR      : CHECK` |
| System ready | `FLOODALERT ONLINE` | `SYSTEM READY` | `MONITORING WATER` | `STATUS: STANDBY` |
| Inisialisasi sensor | `SENSOR INIT` | `MEDIAN-5 FILTER` | `SAMPLES:n/5` | `WAITING...` |
| Monitor | `FLOODALERT SYSTEM` | `STATUS: AMAN` | `ADC:<raw>  V:<volt>` | `MODE:auto` |
| Alarm | `!!! WATER ALERT !!!` | `STATUS: AIR TINGGI!` | `ADC:<raw>  V:<volt>` | `ALARM: ON` |
| Sensor rusak | `!! SENSOR FAULT !!` | `STATUS: SENSOR?` | `ADC: INVALID` | `CHECK SENSOR WIRE` |

Logo ASCII pada layar kedua (tepat 20 kolom per baris, tanpa karakter Unicode):

```text
  ____  _     ___
 |  __|| |   / _ \
 | |_  | |  | | | |
 |_|   |_|  |_| |_|
```

Alamat LCD dipindai otomatis (0x27 lalu 0x3F) dan hasilnya dicetak di Serial Monitor. Jika pemindaian gagal, firmware melaporkan `LCD I2C tidak terdeteksi` dengan jelas.

Keamanan web: header `Cookie`, `Origin`, dan `Host` diregistrasi sebelum `server.begin()`; validasi Origin bersifat eksak; perubahan konfigurasi dan override hanya diterima melalui POST; LED hijau tidak menyala sebelum sensor tervalidasi.

Status alamat LCD, tegangan SDA/SCL ≤3,6 V, kalibrasi sensor, dan dimensi enclosure **masih menunggu bukti fisik** — lihat `docs/QUALITY-BAR.md`.
