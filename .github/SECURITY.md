# Kebijakan Keamanan

## Versi yang didukung

| Versi | Didukung |
| --- | --- |
| `main` (terbaru) | Ya |
| Rilis lama | Tidak |

## Melaporkan kerentanan

Jangan membuka Issue publik untuk masalah keamanan. Gunakan pelaporan
kerentanan privat GitHub:

[Laporkan kerentanan](https://github.com/FlintsXzzz/floodalert/security/advisories/new)

Sertakan langkah reproduksi, dampak, dan berkas yang terpengaruh. Kami berusaha
membalas dalam 48 jam dan menutup masalah yang terkonfirmasi dalam 14 hari.

## Catatan keamanan proyek ini

FLOODALERT kini memuat firmware ESP32 dengan dashboard lokal. Perangkat
dirancang untuk **trusted LAN** dan bukan untuk internet publik; firmware
**tidak** mengimplementasikan TLS pada dashboard, **tidak** mengklaim HSTS,
dan keamanan bergantung pada akses jaringan yang benar-benar terpercaya.
Compile lolos **bukan** bukti kondisi hardware; status gerbang perangkat keras
tetap PENDING.

### Autentikasi dashboard

- Token dashboard berasal dari `FLOODALERT_TOKEN` di `secrets.h` (git-ignored;
  salin dari `secrets.example.h`) atau, bila `FLOODALERT_TOKEN` tidak didefinisi
  atau tidak valid, dihasilkan **acak 128-bit** (16 byte `esp_fill_random` dengan
  `bootloader_random_enable`/`bootloader_random_disable`, `faSecureRandom`),
  disimpan di NVS kunci `token`. Token acak = 32 hex huruf kecil; token manual
  (`faValidConfiguredToken`) = 32..64 karakter cookie-safe `[A-Za-z0-9_.-]`,
  `FA_TOKEN_MAX_LEN = 64`, perbandingan waktu-konstan `faTokenEquals`, token
  kosong/lemah ditolak. `FLOODALERT_TOKEN` tidak sama dengan sandi OTA dan tidak
  dipakai untuk MQTT.
- **Token tidak pernah dicetak** ke Serial, LCD, log, status, atau artefak
  build; **token tidak dibuat di dalam repositori** dan **tidak ada keluaran
  secret**. Tidak ada token turunan MAC. Token disimpan NVS plaintext. Sajikan
  token sekali dengan cara aman di jaringan tepercaya lalu **enrol** sekali;
  sebelum `tokenEnrolled` permintaan ditolak `401 Token belum terdaftar`.
- Token **tidak boleh dikirim di query URL**. Autentikasi hanya melalui cookie
  `floodalert_auth` (`HttpOnly; SameSite=Strict; Path=/`; flag `Secure` ditambah
  hanya bila `FLOODALERT_COOKIE_SECURE` dan dilayani di balik TLS; tidak ada
  HSTS). Enrolmen hanya **POST `/`** dengan token di badan `text/plain` (bukan
  field form `t`, bukan URL), memerlukan Origin sah, menyimpan `enrolled`,
  mengembalikan `302` + `Set-Cookie`, token tidak dikembalikan. Contoh baris
  perintah perlu header Origin, mis.
  `curl -X POST -H "Origin: http://floodalert.local" -H "Content-Type: text/plain" --data '<token>' http://floodalert.local/`.
  Firmware tidak memakai header `X-FLOODALERT-TOKEN`.
- Header keamanan pada semua respons (`sendHeaders()`):
  `Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline';
  script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'`;
  `X-Frame-Options: DENY`; `X-Content-Type-Options: nosniff`;
  `Referrer-Policy: no-referrer`; `Cache-Control: no-store`. Tidak ada klaim TLS.
- `server.collectHeaders` dipanggil sebelum `server.begin()` dengan array nama
  header (bukan inisialisasi kurung-kurawal): `const char *collectHeaders[] =
  {"Cookie", "Origin", "Host", "Content-Length"}; server.collectHeaders(collectHeaders, 4);`.

### Proteksi endpoint dan Origin

- Hanya **mutasi** memakai POST. `/api/config` (penulisan) dan `/api/override`
  **hanya POST** (metode lain `405 Metode harus POST`); `/` POST hanya untuk
  enrolmen. `/api/status`, `/api/config` (baca, `delay_s`, `sensor_on`,
  `sensor_off`, `mode`; memerlukan auth), `/api/history`, `/api/export`, `/chart`,
  dan `/` (GET) adalah endpoint baca. `/api/status` **publik** (tidak digate
  auth; 20 kunci + `sensor_fault`; mode 4-level menambah 15 kunci dashboard). `/api/config` baca **memerlukan token**.
- `/api/history`, `/api/export`, dan `/chart` **publik secara bawaan**; build
  dengan `FLOODALERT_AUTH_PUBLIC_READS` mewajibkan token dashboard untuk ketiga
  endpoint baca ini. `/` dan `/api/status` tidak berubah. `GET` **tidak
  memutasi**; `/api/override` `GET` ditolak `405`; `/api/config` tulis hanya
  POST; `/api/config` `GET` tanpa argumen hanya baca-bertoken, bukan mutasi.
- Mutasi (`POST /` enrolmen, `POST /api/config`, `POST /api/override`) memanggil
  `originAllowed()` + `faOriginAllowed()`: **Origin wajib** (hilang => `403
  Origin ditolak`); skema `http`/`https`; authority (host + port) **tepat sama
  dengan `Host`** (host case-insensitive, port default 80/443 dinormalisasi,
  port eksplisit valid 1..65535); hanya skema + authority tanpa userinfo,
  path, query, atau fragment; tanpa pencocokan `endsWith`. Origin baca tidak
  diperiksa. Pemeriksaan Origin dilakukan **sebelum** auth/throttle; validasi
  argumen dilakukan **sebelum** pembatasan laju agar masukan buruk tidak memakai
  slot.
- Penulisan dibatasi satu aksi per **300 ms** (`ACTION_GATE_MS = 300UL`),
  `429 Terlalu cepat` + `Retry-After`, **terpisah** dari throttle autentikasi.
- **Throttle autentikasi per IP sumber** (`faClientIp`, `remoteIP`): tabel
  `FA_AUTH_IP_SLOTS = 4`, **bukan global lockout** (satu klien salah tidak
  memblokir admin di IP lain); `faAuthBackoffMs`: dua percobaan bebas, lalu
  1 s, 2 s, 4 s ... **cap 60 s**, `429 Terlalu banyak percobaan` +
  `Retry-After`, reset `authNoteSuccess`, tidak permanen, terpisah dari
  `ACTION_GATE_MS`. Respons `401` token salah tidak membocorkan token.
- Origin yang ditolak mengembalikan `Origin ditolak`. Tidak ada mutasi lewat
  GET; perintah Origin hilang ditolak.

### AP fallback WiFi

- STA memakai `FLOODALERT_SSID`/`FLOODALERT_PASS` (kredensial WiFi 2,4 GHz,
  `secrets.h`); bila `FLOODALERT_SSID` kosong atau STA tidak tersambung dalam
  `STA_TIMEOUT_MS = 20000`, fallback **AP** `FLOODALERT-XXXX` (XXXX = 4 digit
  heksadesimal MAC terakhir **nama SSID** saja, bukan sandi), `192.168.4.1`,
  mDNS `floodalert.local`.
- Sandi AP **tidak turunan MAC**, **tidak konstanta publik**, **tidak dibuat di
  repositori**: opsional `FLOODALERT_AP_PASS` dipakai hanya bila
  `faValidApPass` (8..63 karakter ASCII printable, tidak satu karakter berulang;
  `static_assert` 8..63); bila absent/lemah firmware membuat **sandi acak
  per perangkat** 128-bit (`faSecureRandom`, `faBytesToHex`, 32 hex), disimpan
  NVS kunci `ap_pass`, **persisten**. Sandi AP hanya dicetak ke Serial lokal
  untuk provisioning di `startAccessPoint()`. Perangkat trusted LAN; **tidak
  TLS**; **status AP fallback tidak diverifikasi hardware**.

### OTA (ArduinoOTA)

- **OTA mati secara bawaan**; hanya dikompilasi & aktif bila `FLOODALERT_OTA_PASS`
  didefinisikan (`secrets.h` atau build flag). `FLOODALERT_OTA_PASS` `faValidOtaPass`:
  panjang **12..64**, **>=3 dari 4 kelas** (huruf kecil, huruf besar, angka,
  simbol), **tidak satu karakter berulang**; `static_assert` panjang 12..64;
  sandi **tidak boleh sama dengan token dashboard**; sandi lemah/sama = OTA
  tidak aktif (fail-closed). listen `floodalert.local:8266`.
- Sandi OTA memberi **integritas, bukan autentisitas**. **Tidak ada firmware
  signing kecuali benar-benar dibangun & ditandatangani.** Signed OTA opsional
  `FLOODALERT_OTA_SIGNED` + `FLOODALERT_OTA_PASS` + build flag **`-DUPDATE_SIGN`**
  (`#error` bila tanpa) + `public_key.h` (git-ignored; template
  `public_key.example.h`; kunci **publik** RSA `PUBLIC_KEY`/`PUBLIC_KEY_LEN`;
  `UpdaterRSAVerifier`, `HASH_SHA256`, `ArduinoOTA.setSignature`); **fail-closed**
  bila `public_key.h` tiada. **Kunci privat disimpan aman di luar repositori;
  tidak pernah di-commit, tidak dibuat repo, tidak ada keluaran kunci.** Binary
  ditandatangani; tanpa itu OTA hanya sandi.
- **Sandi OTA tidak dibuat di repositori, tidak ada keluaran secret.** Env CI
  `esp32dev-ota` dan `esp32dev-mqtt-ota` memakai sandi **dummy publik CI-only**
  `Ci-0ta-Passw0rd!` (memenuhi aturan) hanya untuk uji kompilasi/flash CI —
  **jangan di-flash ke perangkat nyata**; pakai `FLOODALERT_OTA_PASS` privat.
- `FLOODALERT_OTA_SIGNED`/`UPDATE_SIGN` bukan di env CI bawaan.

### MQTT

- MQTT juga **opt-in** (`FLOODALERT_ENABLE_MQTT` + `FLOODALERT_BROKER`
  non-placeholder; `192.0.2.10` TEST-NET-1 hanya CI kompilasi; tanpa define
  tidak ada kode MQTT). **Tujuh** entitas discovery Home Assistant; prefiks
  `floodalert`; **tidak memakai ulang token dashboard**; trusted LAN.
- Kredensial broker `FLOODALERT_MQTT_USER` + `FLOODALERT_MQTT_PASS` **keduanya
  atau tidak sama sekali**; **default tanpa kredensial plaintext**; kredensial
  terpisah, tidak `FLOODALERT_TOKEN`. **TLS opsional `FLOODALERT_MQTT_TLS`**:
  `WiFiClientSecure`, `setCACert`, **`FLOODALERT_MQTT_CA_CERT` wajib** (CA PEM;
  `#error` bila tiada), **tanpa `setInsecure`, tanpa bypass CA**, port
  `FLOODALERT_MQTT_PORT` default **1883** atau **8883** TLS. **Client id MQTT
  acak per boot non-MAC**; id perangkat HA/topic memakai 6 hex MAC
  (`faMqttDeviceId`) untuk penamaan, bukan rahasia. Hanya aktif di `NET_STA`.
  LWT dipasang sebelum CONNECT. Broker bawaan `192.0.2.10` TEST-NET-1 hanya
  uji kompilasi; ganti broker nyata + kredensial dikelola sebelum dipakai.
- Jangan commit kata sandi, token, kunci API, kunci tanda tangan, atau data
  pribadi siswa. `secrets.h` dan `public_key.h` git-ignored. Pertahankan
  placeholder `[Isi]` untuk NIS dan data hasil pengujian sampai diisi secara
  sengaja oleh kelompok.
- `Juknis.pdf` dan `Pembagian.pdf` ikut disalin dari proyek lama yang sudah
  publik. Periksa kembali isi `Pembagian.pdf` bila data anggota tidak ingin
  dipublikasikan; berkas dapat dihapus dari repositori ini.
- Workflow CI hanya memiliki izin `contents: read`, tidak memakai secrets,
  dan tidak mengunggah artefak. Dependabot hanya memantau versi GitHub Actions.

## Pembaruan 2026-11-29

- `server.collectHeaders` wajib dipanggil sebelum `server.begin()` dengan array nama header, bukan inisialisasi kurung-kurawal: `const char *collectHeaders[] = {"Cookie", "Origin", "Host", "Content-Length"}; server.collectHeaders(collectHeaders, 4);`. Bentuk `server.collectHeaders({"Cookie",...}, 4)` sudah **tidak** dipakai; tanpa ini `server.header("Cookie")` kosong dan endpoint terlindungi menolak akses.
- Cookie `floodalert_auth` memakai `HttpOnly; SameSite=Strict; Path=/`; flag `Secure` ditambah hanya bila `FLOODALERT_COOKIE_SECURE` (dan dilayani di balik TLS); tidak ada HSTS. Token tidak pernah dikirim di query URL dan tidak dicetak; enrollment hanya melalui POST ke `/` dengan badan `text/plain` + Origin sah.
- Validasi Origin memakai `faOriginAllowed()`: skema harus http/https, authority (host + port) sama persis dengan `Host` (case-insensitive), port default dinormalisasi, port eksplisit valid, serta menolak userinfo/path/query/fragment/suffix-domain; Origin hilang ditolak; `Origin ditolak`. Pemeriksaan `endsWith(host)` sudah dihapus.
- `/api/config` dan `/api/override` menerima penulisan hanya dengan POST (405 untuk metode lain); Origin + token wajib; keduanya tetap memakai pembatas laju `ACTION_GATE_MS = 300UL`; GET tidak memutasi.
- Token dashboard bukan turunan MAC, bukan konstanta, tidak dicetak; random 128-bit (32 hex) atau `FLOODALERT_TOKEN` valid. Perangkat ditujukan untuk LAN tepercaya; TLS tidak diimplementasikan pada dashboard.
- MQTT tetap opsional; kredensial broker `FLOODALERT_MQTT_USER`/`FLOODALERT_MQTT_PASS` (keduanya atau tidak) dan TLS terverifikasi `FLOODALERT_MQTT_TLS` + `FLOODALERT_MQTT_CA_CERT` opsional; default plaintext tanpa kredensial hanya trusted LAN; tidak memakai token dashboard.
