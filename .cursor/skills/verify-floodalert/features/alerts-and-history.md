# Alerts dan history

Alerts menampilkan peringatan aktif dan riwayatnya per perubahan level, dan
History menampilkan grafik langkah level dalam rentang waktu terpilih.

## Sub-features

- `alerts-active` menampilkan alert aktif pada tab pertama.
- `alerts-history-tab` menampilkan riwayat pada tab kedua.
- `alerts-acknowledge` menandai satu alert atau semua lewat tombolnya.
- `history-range` memilih rentang `1h`/`6h`/`24h`.
- `history-chart` menampilkan grafik dan ringkasannya untuk screen reader.

## How to get to it (user POV)

- Pilih link `Alerts` (badge sr-only ` open alerts`) atau `History` di
  navigasi utama.
- Buka langsung `http://127.0.0.1:5173/#alerts` atau `#history`.
- Naikkan skenario demo ke Level 4 untuk memicu alert BAHAYA.

## Driving it with agent-browser

Preconditions:

- Dashboard sehat dan doctor lolos.
- Mode demo aktif; skenario awal Normal menghasilkan nol alert aktif.

- **Alert muncul pada Level 4.** Pilih skenario demo `Level 4` lewat dialog demo, lalu buka `http://127.0.0.1:5173/#alerts`. Jalankan `agent-browser snapshot`: tablist `Alert lists` menunjukkan `Active (N)` dengan N tak-nol dan panel `#alert-panel` memuat peringatan BAHAYA.
- **Tab riwayat.** Klik tab `History` (`#tab-history`) memakai ref snapshot, snapshot lagi. Panel berganti ke daftar riwayat tanpa menghapus tab aktif.
- **Acknowledge satu.** Klik tombol berlabel `Acknowledge: <judul>` pada item. Snapshot ulang: item itu hilang dari Active tetapi tetap bisa dilihat lewat tab History bila tercatat di sana.
- **Rentang history.** Buka `#history`, klik tombol `24h` dalam grup `Time range`. Jalankan `agent-browser snapshot`: tombol `24h` berlabel `aria-pressed=true` dan grafik langkah punya ringkasan aksesibel.
- **Bukti.** `agent-browser screenshot "/tmp/floodalert-verify/$RUN_ID/alerts-level4.png"` (dan screenshot history) disimpan sebagai `alerts-level4.*`/`history-range.*` di `/tmp/floodalert-verify/$RUN_ID/` dan menunjukkan judul halaman serta keadaan sesudah aksi.

## Gotchas

- Alert bergantung pada perubahan level dari simulator; tanpa perubahan skenario, daftar aktif bisa kosong secara sah.
- History live bergantung pada penumpukan saat tab terbuka dan fallback bila perangkat belum menyediakan `/api/levels` — hanya klaim demo yang deterministik di sini.
- Judul item acknowledge menyertakan judul alert persis; pakai ref snapshot, bukan tebakan teks.
- Banner kritis `role="alert"` dengan tombol Acknowledge global bisa muncul bersamaan; jangan keliru mengklaimnya sebagai tab Alerts.
