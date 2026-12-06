# Web/API tertanam firmware

Firmware ESP32 menyajikan dashboard tertanam di `/`, grafik riwayat di
`/chart`, dan API JSON di `/api/*` dari perangkat yang sama.

## Sub-features

- `fw-root` menyajikan `INDEX_HTML` publik di `GET /`.
- `fw-status` mengembalikan status JSON publik di `GET /api/status`.
- `fw-config` membaca dan mengubah konfigurasi hanya lewat `POST /api/config`.
- `fw-override` mengubah mode hanya lewat `POST /api/override`.
- `fw-history` menyediakan riwayat dan ekspor CSV di `/api/history` dan `/api/export`.
- `fw-chart` menyajikan `CHART_HTML` di `GET /chart`.

## How to get to it (user POV)

- Buka alamat perangkat di browser, mis. `http://192.168.1.42/`.
- Dari dashboard tertanam, ikuti tautan `Kembali ke dashboard` di `/chart`.
- Untuk mode: admin menekan tombol `Otomatis`, `Senyap`, atau `Uji` di
  dashboard tertanam (perlu enrollment token).

## Driving it with agent-browser

Preconditions:

- Prasyarat konkret: ESP32 ter-flash build yang relevan dan terhubung LAN/AP,
  alamatnya diketahui, dan untuk mutasi token enrollment tersedia
  (32–64 karakter aman-cookie, bukan sandi OTA).

- **Status publik.** Jalankan `curl -fsS http://<alamat-perangkat>/api/status`. Hasil yang diharapkan adalah JSON 20 kunci untuk build default atau 35 kunci untuk build 4-level. Tanpa perangkat, perintah ini gagal — laporkan verified-unreachable dengan alamat yang dicoba.
- **Dashboard.** Jalankan `agent-browser open http://<alamat-perangkat>/` lalu `agent-browser snapshot`. Judul `FLOODALERT` dan keadaan `AMAN`/`AIR TINGGI!`/`SENSOR?` terlihat; simpan screenshot sebagai bukti.
- **Bacaan terproteksi.** Jalankan `curl -s -o /dev/null -w "%{http_code}" http://<alamat-perangkat>/api/config`. Tanpa cookie enrollment, hasil yang diharapkan adalah 401.
- **Mutasi.** Hanya dengan Origin yang sama persis scheme+authority dengan Host: `curl -fsS -X POST -H "Origin: http://<alamat-perangkat>" -d "mode=test" http://<alamat-perangkat>/api/override`. GET tidak boleh memutasi apa pun.

## Gotchas

- Tidak ada harness HTTP host: `tests/native` hanya mengompilasi `logic.h`, dan tes repo memeriksa string sumber, bukan respons live. Compile lolos bukan bukti fisik.
- `/api/status` selalu publik, tetapi readback `/api/config` dan (bila `FLOODALERT_AUTH_PUBLIC_READS` aktif) history/export/chart butuh cookie token.
- Enrollment token memakai body POST polos ke `/` tanpa argumen `t`; token di query URL sengaja ditolak dan token tidak pernah dicetak firmware.
- Mutasi dibatasi gerbang 300 ms (429 `Terlalu cepat`); UI tertanam mencoba ulang sekali setelah 350 ms.
- Env build `esp32dev-ota` dan `esp32dev-mqtt-ota` memakai sandi contoh publik untuk CI saja — jangan pernah di-flash ke perangkat nyata.
- Hardware gate (foto LCD, tegangan SDA/SCL 3,3 V, satu sumber 5 V, kalibrasi ambang nyata) terpisah dari surface web ini dan hanya lulus dengan bukti pengukuran.
