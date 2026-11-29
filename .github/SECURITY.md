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
dirancang untuk **trusted LAN** dan bukan untuk internet publik.

- Token dashboard berasal dari `FLOODALERT_TOKEN` di `secrets.h` (git-ignored)
  atau 12 digit heksadesimal dari `ESP.getEfuseMac()`. Enrol sekali lewat
  `curl -d t=<token> http://floodalert.local/` (POST, token di badan request,
  bukan URL) untuk mendapat cookie `floodalert_auth` (HttpOnly, SameSite=Strict).
  Token MAC dapat dihitung oleh
  siapa pun di LAN; gunakan token buatan bila jaringan tidak benar-benar
  terpercaya.
- `/api/status` dan `/chart` dapat dibaca publik. `/api/override`, baca
  `/api/config`, dan tulis `/api/config` memerlukan cookie yang valid;
  penulisan dibatasi satu aksi per 300 ms;
  validasi argumen dilakukan sebelum pembatasan agar masukan buruk tidak
  memakai slot.
- OTA bersifat opt-in: hanya aktif bila `FLOODALERT_OTA_PASS` berisi minimal
  8 karakter, listen di `floodalert.local:8266`. Kata sandi OTA **tidak**
  boleh memakai token dashboard; keduanya memberikan hak yang berbeda dan
  token MAC mudah ditebak di LAN. Env `esp32dev-ota` dan `esp32dev-mqtt-ota`
  hanya untuk verifikasi CI dengan kata sandi contoh yang publik — jangan
  flash ke perangkat nyata; pakai `FLOODALERT_OTA_PASS` privat.
- MQTT juga opt-in (`FLOODALERT_ENABLE_MQTT`). Broker bawaan secara sengaja
  memakai alamat TEST-NET-1 `192.0.2.10` untuk pemeriksaan kompilasi; ganti
  dengan broker nyata dan kredensial yang dikelola kelompok sebelum dipakai.
- Jangan commit kata sandi, token, kunci API, atau data pribadi siswa.
  Pertahankan placeholder `[Isi]` untuk NIS dan data hasil pengujian sampai
  diisi secara sengaja oleh kelompok.
- `Juknis.pdf` dan `Pembagian.pdf` ikut disalin dari proyek lama yang sudah
  publik. Periksa kembali isi `Pembagian.pdf` bila data anggota tidak ingin
  dipublikasikan; berkas dapat dihapus dari repositori ini.
- Workflow CI hanya memiliki izin `contents: read`, tidak memakai secrets,
  dan tidak mengunggah artefak. Dependabot hanya memantau versi GitHub Actions.
