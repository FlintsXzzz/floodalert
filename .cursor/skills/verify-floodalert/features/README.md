# Peta fitur verifikasi FLOODALERT

Direktori ini adalah sumber terpelihara untuk memverifikasi perilaku
user-facing FLOODALERT. Baca indeks ini sebelum menggerakkan aplikasi, lalu
pakai berkas fitur yang cocok sebagai resep.

## Prasyarat baseline

- Launch dashboard di `http://127.0.0.1:5173` mengikuti **Launch** di
  `../SKILL.md`, dengan run bukti di `/tmp/floodalert-verify/$RUN_ID`.
- `node_modules` terpasang via `npm install --no-package-lock` di
  `dashboard/` (repo tanpa lockfile; jangan buat `package-lock.json`).
- Profil browser baru: mode default demo, skenario awal Normal. Kunci
  `localStorage floodalert:mode`/`floodalert:deviceUrl` dari sesi lama bisa
  membuat boot langsung ke live — mulai dari profil bersih atau bersihkan
  storage dulu.
- Jalankan doctor dan tuntut URL + PID dari run ini:
  `bash .cursor/skills/verify-floodalert/scripts/doctor.sh http://127.0.0.1:5173 /tmp/floodalert-verify/$RUN_ID/vite.pid`
- Jangan pernah menggerakkan instance yang bukan buatan run ini.

## Konvensi menggerakkan

- Mulai setiap resep dari keadaan baseline kecuali prasyaratnya berkata lain.
- Utamakan peran ARIA dan nama aksesibel daripada selector CSS atau posisi
  DOM. Dashboard tidak punya `data-testid`.
- Snapshot dulu (`agent-browser snapshot`), pakai ref `eNN` terbaru, snapshot
  lagi setelah perubahan tampilan. Perlakukan perintah sebagai literal.
- Kembalikan data bibit setelah mutasi. Jangan hapus artefak bukti saat
  cleanup (bukti tetap di `/tmp/floodalert-verify/$RUN_ID/`).

## Bukti dan pelaporan skip

- Tangkap aksi pengguna **dan** keadaan sesudahnya, bukan hanya layar akhir.
- Bukti UI memuat snapshot ARIA dan screenshot dengan identitas aplikasi
  terlihat (badge `DEMO DATA`/`LIVE DEVICE`, judul halaman).
- Bukti mutasi memuat bacaan kedua read-only dari tampilan terpisah.
- Catat ID fitur dan titik masuk yang dipakai di setiap artefak.
- Jalan yang tidak terjangkau dilaporkan dengan perintah yang dicoba dan
  prasyarat yang belum terpenuhi; jangan laporkan skip sebagai terverifikasi
  lewat jalur lain.

## Kontrak berkas fitur

Setiap berkas fitur mulai dengan judul H1 dan satu paragraf perilaku yang
terlihat pengguna, lalu memakai tepat empat H2 berikut secara berurutan:

1. `Sub-features` — daftar ID pendek, satu baris per perilaku.
2. `How to get to it (user POV)` — semua titik masuk pengguna.
3. `Driving it with agent-browser` — mulai dengan `Preconditions:` dan
   bullet berlabel yang memasangkan aksi pengguna dengan perintah persis dan
   hasil teramati.
4. `Gotchas` — jebakan yang bisa membuang atau menggugurkan run.

Detail implementasi di luar yang perlu untuk menggerakkan tidak masuk map.

## Fitur

- [Status overview](./overview-status.md) — hero level, gauge, cermin LCD,
  dan skenario demo deterministik.
- [Sumber data perangkat](./device-data-source.md) — sakelar demo/live,
  alamat perangkat, dan batas kontrak live.
- [Alerts dan history](./alerts-and-history.md) — tab alert aktif/riwayat,
  acknowledge, dan rentang waktu history.
- [Web/API tertanam firmware](./firmware-embedded-web.md) — dashboard dan
  chart tertanam ESP32 serta endpointnya; hardware-gated.
