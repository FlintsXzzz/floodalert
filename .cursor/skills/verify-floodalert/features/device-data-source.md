# Sumber data perangkat

Halaman Device membiarkan pengguna memilih sumber data demo atau perangkat
live lewat alamat perangkat, dan menunjukkan keadaan koneksi di pill header.

## Sub-features

- `device-source-demo` memilih radio `Demo data` dan kembali ke simulator.
- `device-source-live` memilih radio `Live device` dan mengisi alamat perangkat.
- `device-connect` mengirim alamat lewat tombol `Connect`.
- `device-pill` menampilkan Connecting/Online/Delayed/Offline/Unreachable.

## How to get to it (user POV)

- Pilih link `Device` di navigasi utama.
- Buka langsung `http://127.0.0.1:5173/#device`.

## Driving it with agent-browser

Preconditions:

- Dashboard sehat dan doctor lolos, mulai dari profil browser baru.
- Untuk klaim live yang terverifikasi: ESP32 dengan build
  `FLOODALERT_MODE_4LEVEL` terhubung dan terjangkau dari browser; tanpa itu,
  live hanya boleh dilaporkan sebagai verified-unreachable.

- **Demo tetap dominan.** Buka Device. Jalankan `agent-browser snapshot`. Legenda sr-only `Data source` dengan radio `Demo data` dan `Live device` terlihat, dan radio demo terpilih.
- **Kembali ke demo.** Pilih radio `Demo data` bila live terpilih: `agent-browser snapshot`, klik ref radio dari snapshot (`agent-browser click @eNN`), snapshot lagi. Badge header kembali `DEMO DATA`.
- **Live tanpa perangkat (jalur gagal yang diharapkan).** Pilih radio `Live device`, isi `#dev-url` dengan alamat tak terjangkau, klik `Connect`. Jalankan `agent-browser fill @eNN "http://127.0.0.1:9"` dengan ref input dari snapshot, `agent-browser click @eNN` untuk tombol `Connect`, lalu snapshot. Pill koneksi berakhir Offline/Unreachable — ini bukti jalur gagal, bukan bukti live berfungsi.
- **Bukti.** `agent-browser screenshot "/tmp/floodalert-verify/$RUN_ID/device-source.png"` disimpan sebagai `device-source.*` di `/tmp/floodalert-verify/$RUN_ID/`; untuk live sungguhan, sertakan juga keadaan Online sesudah Connect.

## Gotchas

- Pilihan mode dan alamat tersimpan di `localStorage` (`floodalert:mode`, `floodalert:deviceUrl`); profil lama boot langsung ke live dan terlihat rusak padahal hanya sisa sesi.
- Live hanya bekerja melawan payload build 4-level (`water_level` + `sensors.level_1..4`). Build firmware default satu-tingkat ditolak `parseStatus` dengan `ContractError` — itu batas kontrak, bukan bug yang boleh "diperbaiki" diam-diam di verifier.
- Halaman HTTPS tidak bisa men-poll ESP32 HTTP polos (mixed content), dan asal dashboard harus cocok dengan header CORS firmware; keduanya tampil sebagai Unreachable.
- Dokumentasi lama di repo masih menyebut endpoint firmware "belum ada" di sebagian tempat — percaya perilaku teramati dan `docs/API-CONTRACT.md` sebagai maksud, bukan status.
