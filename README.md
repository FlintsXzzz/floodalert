# FLOODALERT Kelompok 2

Proposal Ujian Praktik Fisika Kelas XII SMAN Cahaya Madani Banten Boarding School, Tahun Ajaran 2026/2027.

FLOODALERT adalah alat peraga peringatan ketinggian air. Alat itu memakai sensor konduktivitas, ESP32, dan LCD 2004 (20×4).

Saat air menyentuh sensor, firmware menyalakan LED merah dan buzzer. LCD menampilkan `AIR TINGGI!`.

Saat air tidak menyentuh sensor, LED hijau menyala. LCD menampilkan `STATUS: AMAN`.

Mode default hanya mempunyai satu tingkat peringatan. Dua ambang `SENSOR_ON` dan `SENSOR_OFF` membentuk histeresis. Mode ini bukan alarm multi-level. Mode ini juga bukan pengukur ketinggian air kontinu.

Mode 4-level bersifat opsional. Aktifkan mode itu dengan `FLOODALERT_MODE_4LEVEL` (ADR-0002). Firmware membaca empat elektroda digital. LCD dan API menampilkan NORMAL, WASPADA, SIAGA, SIAGA TINGGI, atau BAHAYA. Pada mode ini `delay_s` dan mode SILENT tidak memengaruhi peringatan karena buzzer/LED level digerakkan rangkaian papan indikator; keduanya hanya bersifat informatif, dan alarm aktif sejak SIAGA TINGGI.

## Isi repositori

| File | Keterangan |
| ---- | ---------- |
| `proposal_FLOODALERT_Kelompok_2.md` | Proposal lengkap (BAB I–V + lampiran format data) |
| `firmware/FLOODALERT/` | Sketch ESP32, `logic.h`, empat env PlatformIO, `secrets.example.h` |
| `tests/native/` | 73 tes Unity untuk fungsi murni `fa*` (`platform = native`) |
| `tests/repo/` | 112 tes Node untuk kontrak firmware, MQTT, LCD, kebersihan, dan proposal |
| `hardware/enclosure/` | Kotak parametrik OpenSCAD dan `params.csv`. STL tidak disimpan. `cadquery/` berisi sumber CadQuery Rev B suplemen dalam bentuk teks. |
| `dashboard/` | Aplikasi web React dan Vite terpisah. Demo menjadi default. Mode live memakai `/api/status` mode 4-level. Lihat `dashboard/IMPORT-NOTES.md`. |
| `.github/workflows/ci.yml` | Guard proposal, compile, empat env PIO, dan kedua suite tes |
| `docs/QUALITY-BAR.md` | Enam perintah verifikasi dan definisi selesai |
| `docs/lcd-ascii-ui.md` | State machine layar LCD, bahasa desain ASCII, dan pengujian tampilan |
| `docs/calibration.md` | Prosedur kalibrasi LCD, ambang, dan buzzer |
| `Juknis.md`, `Pembagian.md` | Petunjuk teknis dan data pembagian kelompok |
| `LICENSE` | MIT untuk kode, CC BY 4.0 untuk proposal |

Hitung ulang hitungan tes pada tabel itu dengan perintah berikut.

```
grep -h -o 'RUN_TEST(' tests/native/test/*/*.cpp | wc -l
git ls-files tests/repo | grep '\.test\.js$' | xargs grep -h -c '^test(' | awk '{s+=$1} END {print s}'
```

## Perangkat keras

| Pin | Fungsi | Catatan |
| --- | ------ | ------- |
| GPIO34 | Sinyal sensor (ADC1, input-only) | Tanpa pull-up atau pull-down internal. Maksimum 3,3 V. Firmware memakai `pinMode(INPUT)`, `analogReadResolution(12)`, `analogSetPinAttenuation(ADC_11db)`, rentang `FA_ADC_MIN_MV=150` sampai `FA_ADC_MAX_MV=3100`, dan median-5. |
| GPIO26 | LED merah | Melalui resistor 220 Ω. |
| GPIO27 | LED hijau | Melalui resistor 220 Ω. |
| GPIO25 | Buzzer | Lihat catatan buzzer di bawah. |
| GPIO21 dan GPIO22 | Bus I²C ke LCD | Lihat catatan LCD di bawah. |

- Pakai buzzer modul 3 kaki 3,3 V secara langsung. Jika arus buzzer melebihi kemampuan pin ESP32, pasang transistor NPN, resistor basis, dan dioda flyback. Dioda flyback melindungi rangkaian dari beban induktif.
- Jika probe mengambang, terbuka, atau terhubung, firmware membaca nilai tepi. Fungsi `faSensorValid` lalu mengembalikan false. Firmware menjalankan `sensor_fault`. Keadaan fault tidak menampilkan AMAN. Keadaan fault juga tidak menekan peringatan air. Verifikasi kualitas sinyal dan kalibrasi pada perangkat keras nyata.
- Papan aktif: **ESP32 MiniKit MH-ET LIVE V2.0** (micro-USB, bukan DevKit V1 atau USB-C). Pin berlabel **VCC = 5 V**, bukan 3,3 V. `SVP`/`SVN` = GPIO36/39 (input-only). JTAG = GPIO12/13/14/15. `SD0`-`SD3`, `CLK`, `CMD` adalah pin flash: dilarang untuk sinyal. Hindari pin strapping GPIO0/2/5/12/15.
- Pada mode 4-level, pin level mengikuti profil build di `pin_profile.h`: default GPIO32-35 (strobo di L3/GPIO34), atau `-DFLOODALERT_PINS_MINIKIT` untuk L1-L4 = GPIO25/18/27/32 (strobo di L4/GPIO32). Lihat `docs/calibration.md` §7 untuk verifikasi tegangan dan polaritas. Status polaritas dan titik sadap masih `// VERIFIKASI:` sampai pengukuran selesai. Rangkaian transistor pada papan indikator menggerakkan LED level dan buzzer. ESP32 tidak menggerakkan kedua komponen itu pada mode 4-level.
- Verifikasi jenis LCD dari foto bagian belakang LCD sebelum Anda merangkai perangkat. Modul I²C umumnya memakai alamat 0x27 atau 0x3F. Jika LCD ternyata paralel 16 pin, berhenti. Minta desain ulang. Jangan buat varian firmware kedua.
- Turunkan pull-up SDA dan SCL ke 3,6 V atau kurang. Lakukan itu sebelum Anda menyambung LCD ke ESP32. Tegangan itu adalah batas aman GPIO. Caranya: pakai adapter 3,3 V, lepas pull-up 5 V, atau pakai penggeser level.
- Pakai satu sumber 5 V yang diatur. Jangan gabungkan keluaran dua konverter. Jangan hubungkan 5 V ke pin 3V3. Putuskan kabel USB pemrograman saat Anda mengukur rangkaian.
- Pisahkan kotak elektronik dari wadah air. Lihat `hardware/enclosure/README.md`.

## Perintah build dan tes

Jalankan perintah berikut dari akar repositori.

```
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT
pio run -d firmware/FLOODALERT -e esp32dev
pio run -d firmware/FLOODALERT -e esp32dev-mqtt
pio run -d firmware/FLOODALERT -e esp32dev-ota
pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota
pio test -d tests/native -e native
node --test tests/repo/*.test.js
```

Build directory pada mount WSL saling menimpa bila Anda menjalankan env PlatformIO secara paralel. Karena itu, jalankan env PlatformIO satu per satu secara berurutan.

Versi yang terkunci adalah Arduino CLI 1.6.0, core ESP32 3.3.12, dan PlatformIO 6.2.0. Berkas `sketch.yaml` memakai profil bernama `floodalert`. Berkas itu tidak memakai `default_profile`. Perintah `--fqbn` di atas tetap berfungsi.

CI memasang empat library sketch secara eksplisit. Library itu adalah `Adafruit GFX Library` 1.13.0, `Adafruit BusIO` 1.17.4, `LiquidCrystal I2C` 1.1.2, dan `PubSubClient` 2.8. PlatformIO memakai `LiquidCrystal_I2C` 1.1.4.

Env `esp32dev-ota` dan `esp32dev-mqtt-ota` hanya untuk verifikasi CI. Kedua env memakai kata sandi OTA contoh yang publik. Jangan flash kedua env itu ke perangkat nyata. Build firmware Anda sendiri dengan `FLOODALERT_OTA_PASS` privat.

Ukuran build dan hasil tes berubah pada setiap commit. Jalankan keenam perintah verifikasi dari `docs/QUALITY-BAR.md` dan catat outputnya sebagai bukti untuk commit ini. Compile yang lolos bukan bukti fisik.

## Dashboard dan API

Perangkat menyediakan dashboard di `http://floodalert.local`. Nama itu memakai mDNS. Perangkat memakai AP fallback `FLOODALERT-XXXX` bila STA tidak tersambung dalam 20 detik sejak boot.

Halaman `/chart` menampilkan riwayat ADC dan tegangan sensor. Halaman itu tidak memakai CDN.

| Endpoint | Akses | Fungsi |
| -------- | ----- | ------ |
| `GET /` | Publik | Dashboard status dan kontrol mode |
| `GET /api/status` | Publik | 20 kunci status. Kunci itu mencakup sensor dengan `sensor_fault`, alarm, WiFi, dan mode. Mode 4-level menambah 15 kunci dashboard (`device_id`, `online`, `water_level`, `sensors.level_1..4`, `status`, `timestamp`, `wifi`, `firmware`, `ip`). Gabungan ada 35 kunci. |
| `GET /api/config` | Baca dengan token. Tulis bertoken, hanya POST-only dengan Origin. | Mengatur delay 5 sampai 200 detik, `sensor_on` dan `sensor_off`, serta mode |
| `POST /api/override?mode=auto\|silent\|test` | Bertoken dan Origin, POST-only | Mode AUTO, senyap, atau uji. GET ditolak dengan 405. Respons berisi status lengkap 20 kunci. Mode 4-level berisi 35 kunci. |
| `GET /api/history` | Publik. Bertoken bila `FLOODALERT_AUTH_PUBLIC_READS` aktif. | Riwayat 60 sampel JSON dengan kolom `t,raw,v,wet` |
| `GET /api/export` | Publik. Bertoken bila `FLOODALERT_AUTH_PUBLIC_READS` aktif. | Riwayat CSV dengan kolom `t,raw,v,wet` |
| `GET /chart` | Publik. Bertoken bila `FLOODALERT_AUTH_PUBLIC_READS` aktif. | Grafik riwayat ADC dan tegangan sensor |

Token dashboard berasal dari `FLOODALERT_TOKEN` di `firmware/FLOODALERT/secrets.h`. Git mengabaikan berkas itu. Salin berkas itu dari `secrets.example.h`.

Firmware hanya menerima token itu bila `faValidConfiguredToken` menganggap token valid. Token valid mempunyai 32 sampai 64 karakter cookie-safe `[A-Za-z0-9_.-]`. Pemeriksaan itu hanya memeriksa panjang dan charset. Token terkonfigurasi juga tidak boleh sama dengan kata sandi OTA. Firmware menonaktifkan OTA bila keduanya sama.

Jika token tidak terdefinisi atau tidak valid, firmware membuat token acak 128-bit. Token acak berisi 32 hex dari `esp_fill_random` dan `bootloader_random_enable`. Firmware menyimpan token itu di NVS dengan kunci `token`.

Tidak ada token turunan MAC. Firmware tidak mencetak token ke Serial, LCD, atau log. Repositori ini tidak membuat token. Firmware tidak mengeluarkan secret. Jangan kirim token di query URL.

Sediakan token Anda sendiri melalui cara yang aman di jaringan tepercaya. Daftarkan token itu satu kali. Compile dan tes yang lolos bukan bukti perangkat keras.

Autentikasi hanya memakai cookie `floodalert_auth`. Cookie itu membawa `HttpOnly`, `SameSite=Strict`, dan `Path=/`. Cookie memakai `Secure` hanya bila `FLOODALERT_COOKIE_SECURE` aktif di balik TLS. Perangkat tidak memakai HSTS atau TLS.

Enrolmen hanya menerima POST `/`. Kirim token sebagai badan request `text/plain` (bukan field form `t`, bukan query). Jangan kirim token di URL. Request enrolmen juga wajib membawa Origin yang sah.

```bash
curl -X POST -H "Origin: http://floodalert.local" -H "Content-Type: text/plain" --data '<token>' http://floodalert.local/
```

GET tidak mengubah state. Tulis `/api/config` hanya melalui POST bertoken. `/api/override` menolak GET dengan 405.

Mutasi wajib membawa Origin dan token. Origin harus sama persis dengan skema `http` atau `https`, authority, dan port tujuan. Fungsi `faOriginAllowed` memeriksa kesamaan itu. Firmware menolak Origin yang salah dengan `Origin ditolak`. Firmware memanggil `server.collectHeaders(...)` untuk header Cookie, Origin, Host, dan Content-Length sebelum `server.begin()` agar keempat header itu terbaca handler.

Firmware membatasi `/api/override` dan tulis `/api/config` sampai satu aksi per 300 ms. Nilai batas itu adalah `ACTION_GATE_MS = 300UL`.

Throttle autentikasi berjalan per IP sumber. Fungsi `faAuthBackoffMs` membatasi percobaan dengan cap 60 detik. Firmware menjawab 429 dengan header `Retry-After`. Batas slotnya adalah `FA_AUTH_IP_SLOTS=4`. Throttle ini bukan lockout global.

Firmware mengirim header `CSP`, `X-Frame-Options: DENY`, `nosniff`, `no-referrer`, dan `no-store`.

Perangkat berjalan di trusted LAN. Perangkat tidak memakai TLS. Token tidak menggantikan TLS.

## Opsi kompilasi

- `FLOODALERT_ENABLE_MQTT` mengaktifkan MQTT dan discovery Home Assistant dengan 7 entitas. Broker berasal dari `FLOODALERT_BROKER`. Nilai broker tidak boleh placeholder. Build dasar tidak berisi kode MQTT bila flag ini mati.
- Kredensial broker memakai `FLOODALERT_MQTT_USER` dan `FLOODALERT_MQTT_PASS`. Isi kedua field atau kosongkan keduanya. Default tidak memakai kredensial plaintext di trusted LAN. Firmware tidak memakai token dashboard sebagai kredensial broker.
- TLS broker memakai `FLOODALERT_MQTT_TLS` dan `FLOODALERT_MQTT_CA_CERT`. Port berasal dari `FLOODALERT_MQTT_PORT`. Default port adalah 1883 atau 8883. Firmware tidak memakai `setInsecure`.
- Broker CI `192.0.2.10` memakai TEST-NET-1. Broker itu hanya untuk uji compile.
- `FLOODALERT_OTA_PASS` mengaktifkan OTA hanya bila Anda mengisi nilai yang valid. OTA mati secara default. Kata sandi minimal 12 karakter. Kata sandi memakai paling sedikit tiga dari empat kelas: huruf kecil, huruf besar, angka, dan simbol. Kata sandi tidak boleh satu karakter berulang. Fungsi `faValidOtaPass` menerima 12 sampai 64 karakter. Layanan OTA mendengarkan di `floodalert.local:8266`.
- Kata sandi OTA tidak boleh sama dengan token dashboard. Kata sandi OTA memberi integritas. Kata sandi OTA tidak memberi autentisitas.
- OTA bertanda tangan bersifat opsional. Aktifkan OTA itu dengan `FLOODALERT_OTA_SIGNED`, `-DUPDATE_SIGN`, dan `public_key.h`. Berkas itu berisi kunci publik. Simpan kunci privat di luar repositori. Tanpa opsi itu, firmware tidak mempunyai signing.
- Env CI `esp32dev-ota` dan `esp32dev-mqtt-ota` memakai sandi dummy publik khusus CI. Jangan flash env itu ke perangkat nyata. Literal sandi dummy tersebut publik khusus CI dan tertulis apa adanya di repositori.
- `FLOODALERT_AP_PASS` adalah sandi opsional untuk AP fallback. Fungsi `faValidApPass` menerima 8 sampai 63 karakter ASCII printable. Sandi tidak boleh satu karakter berulang. Bila sandi tidak terisi atau lemah, firmware membuat sandi acak 128-bit (32 hex) per perangkat. Sandi acak itu hanya dicetak ke Serial lokal saat AP mulai untuk provisioning. Firmware menyimpan sandi acak itu di NVS dengan kunci `ap_pass`. Sandi itu tidak berasal dari MAC. Repositori ini tidak membuat sandi itu.
- `FLOODALERT_AUTH_PUBLIC_READS` dan `FLOODALERT_COOKIE_SECURE` mengatur akses baca publik dan cookie aman. Lihat bagian Dashboard dan API.
- `FLOODALERT_SENSOR_INVERT` membalik logika sensor bila modul terbaca terbalik.
- `FLOODALERT_MODE_4LEVEL` mengaktifkan mode 4-level digital (profil pin di `pin_profile.h`). Mode ini memakai `logic4.h` (ADR-0002). Build memakai flag per build. Contohnya adalah `PLATFORMIO_BUILD_FLAGS=-DFLOODALERT_MODE_4LEVEL pio run -d firmware/FLOODALERT -e esp32dev`. Untuk papan MiniKit tambahkan `-DFLOODALERT_PINS_MINIKIT` pada flag yang sama (hanya valid bersama mode 4-level). Tanpa flag itu, firmware tetap memakai mode 1-level ADC. ESP32 tidak menggerakkan LED level dan buzzer pada mode ini. Komponen itu milik hardware papan. Polaritas dan titik sadap masih `// VERIFIKASI:` sampai pengukuran di `docs/calibration.md` §7 selesai.

## LCD 2004 (20×4) dan antarmuka ASCII

LCD memakai modul 2004 dengan 20 kolom dan 4 baris. Backpack I²C menghubungkan LCD ke SDA GPIO21 dan SCL GPIO22. Firmware memakai `LiquidCrystal_I2C(lcdAddr, 20, 4)`. Buffer firmware berisi 21 karakter per baris. LED hijau tetap mati sampai sensor lolos validasi.

State machine `FaLcdState` menampilkan lima layar startup secara berurutan.

1. Power on. Durasi target sekitar 1 detik.
2. Logo ASCII. Durasi target sekitar 1 detik.
3. Initialization dengan bilah progres dari empat tonggak nyata. Durasi target sekitar 1 detik.
4. Hardware check. Durasi target sekitar 1,1 detik.
5. System ready. Durasi target sekitar 0,6 detik.

Firmware lalu masuk ke monitoring. Layar sensor fault menggantikan system ready bila sensor gagal validasi. Alarm air selalu mendahului layar dekoratif.

Setiap baris LCD berisi tepat 20 karakter. Firmware menulis ulang hanya baris yang berubah. Cara itu mencegah kedip. Persingkat durasi dengan `-DFLOODALERT_BOOT_FAST`. Lewati durasi dengan `-DFLOODALERT_BOOT_SKIP`. Baca rincian di [dokumentasi antarmuka ASCII LCD](docs/lcd-ascii-ui.md).

| Layar | Baris 0 | Baris 1 | Baris 2 | Baris 3 |
|---|---|---|---|---|
| Power on | `FLOODALERT` | `SYSTEM START` | - | - |
| Logo ASCII | lihat blok di bawah | - | - | - |
| Initialization | `FLOODALERT v0.2.0` | `[####..............]` | `INITIALIZING...` | `PLEASE WAIT <spinner>` |
| Hardware check | `HARDWARE CHECK` | `ESP32       : OK` | `LCD 2004    : OK/NO` | `SENSOR      : CHECK` |
| System ready | `FLOODALERT ONLINE` | `SYSTEM READY` | `MONITORING WATER` | `STATUS: STANDBY` |
| Inisialisasi sensor | `SENSOR INIT` | `MEDIAN-5 FILTER` | `SAMPLES:n/5` | `WAITING...` |
| Monitor | `FLOODALERT SYSTEM` | `STATUS: AMAN` | `ADC:<raw>  V:<volt>` | `MODE:auto` |
| Alarm | `!!! WATER ALERT !!!` | `STATUS: AIR TINGGI!` | `ADC:<raw>  V:<volt>` | `ALARM: ON` |
| Sensor rusak | `!! SENSOR FAULT !!` | `STATUS: SENSOR?` | `ADC: INVALID` | `CHECK SENSOR WIRE` |

Layar kedua menampilkan logo ASCII berikut. Setiap baris berisi tepat 20 kolom. Logo tidak memakai karakter Unicode.

```text
  ____  _     ___
 |  __|| |   / _ \
 | |_  | |  | | | |
 |_|   |_|  |_| |_|
```

Firmware memindai alamat LCD secara otomatis. Firmware mencoba 0x27 lalu 0x3F. Hasil pemindaian tercetak di Serial Monitor. Bila pemindaian gagal, firmware melaporkan `LCD I2C tidak terdeteksi`.

Status alamat LCD, tegangan SDA dan SCL 3,6 V atau kurang, kalibrasi sensor, dan dimensi enclosure masih menunggu bukti fisik. Lihat `docs/QUALITY-BAR.md`.

## Status dan batasan

Proposal masih berisi placeholder `[Isi]` untuk NIS dan data hasil pengujian.

Tentukan ambang sensor dari kalibrasi. Nilai `batasAir = 1500` bukan nilai final.

Pengukuran final, foto dokumentasi, dan uji perangkat keras nyata belum selesai. Compile yang lolos bukan bukti fisik.

## Lisensi

Kode berlisensi MIT. Proposal dan dokumen lain berlisensi CC BY 4.0. Lihat `LICENSE`.
