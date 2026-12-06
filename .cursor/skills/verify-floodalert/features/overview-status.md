# Status overview

Overview menunjukkan level air saat ini (NORMAL/WASPADA/SIAGA/SIAGA
TINGGI/BAHAYA), elektroda basah, dan cermin LCD dari state machine yang sama,
dalam mode demo maupun live.

## Sub-features

- `overview-hero` menampilkan label level, `Level N / 4`, dan status aman.
- `overview-gauge` menampilkan gauge level dengan nama aksesibel.
- `overview-lcd` menampilkan empat baris LCD pada cermin `<pre>`.
- `overview-demo-scenario` mengganti keadaan lewat radio skenario demo.

## How to get to it (user POV)

- Pilih link `Overview` di navigasi utama (`aria-label="Main"`).
- Buka langsung `http://127.0.0.1:5173/#overview`.
- Di viewport desktop, radio skenario ada langsung di region `DEMO MODE`
  (sidebar); di mobile lewat dialog demo (tombol berlabel aksesibel
  `Open demo scenarios`).

## Driving it with agent-browser

Preconditions:

- Dashboard sehat di `http://127.0.0.1:5173` dan doctor lolos.
- Profil browser baru sehingga mode demo dan skenario Normal aktif.

- **Verifikasi identitas demo.** Buka Overview. Jalankan `agent-browser open http://127.0.0.1:5173/#overview` lalu `agent-browser snapshot`. Badge `DEMO DATA` terlihat dan judul tab berakhiran `(demo)`.
- **Skenario Normal.** Klik radio `Normal` di region `DEMO MODE`. Jalankan `agent-browser snapshot` untuk menemukan ref radio, `agent-browser click @eNN` dengan ref dari snapshot terbaru, lalu `agent-browser snapshot` lagi. Hero `#hero-h` membaca NORMAL dan teks `Level 0 / 4` terlihat.
- **Skenario Level 4.** Pilih radio `Level 4` dengan cara yang sama, lalu snapshot lagi. Hero membaca BAHAYA, teks `Level 4 / 4` dan `Not safe.` terlihat, dan gauge berperan img dengan label `Level 4 of 4`.
- **Bukti.** Jalankan `agent-browser eval "document.title"` dan `agent-browser screenshot "/tmp/floodalert-verify/$RUN_ID/overview-level4.png"`. Simpan output eval dan screenshot ke `/tmp/floodalert-verify/$RUN_ID/overview-level4.*`; keduanya menunjukkan BAHAYA dan identitas DEMO DATA.

## Gotchas

- Simulator demo bergerak sendiri (satu elektroda sekitar 1,2 dtk); hanya Normal dan Level 4 yang deterministik untuk screenshot. Keadaan terpilih pada radio bisa tertinggal satu tick dari hero/judul — percayai hero (`BAHAYA`, `Level 4 / 4`), bukan atribut checked radio.
- Ungkapan demo awal setelah profil baru tidak selalu Normal (bisa langsung naik dari level rendah); pilih radio yang diinginkan sebelum mengklaim keadaan awal.
- Judul tab berakhiran `(demo)` hanya di mode demo — jangan pakai sebagai bukti live.
- Polling data 2 dtk (Delayed 5 dtk, Offline 9 dtk): tunggu teks keadaan, bukan sleep tetap.
- Badge alert di navigasi punya teks sr-only; snapshot ARIA penuh lebih bisa diandalkan daripada potongan teks.
