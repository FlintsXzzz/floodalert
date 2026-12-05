# Optimasi Dynamic Context Pruning (DCP) untuk OpenCode

Tanggal: 2026-12-05 · Plugin: `@tarquinen/opencode-dcp@3.2.0` · Konteks: model 256K token

## Ringkasan eksekutif

1. **Kondisi saat ini = default upstream sepenuhnya.** File `/home/hype/.config/opencode/dcp.jsonc` hanya berisi `$schema` (3 baris), sehingga nilai default plugin yang berlaku. Default tersebut absolut: `minContextLimit: 50000`, `maxContextLimit: 100000` — untuk jendela 256K itu berarti reminder mulai aktif di ±19,5% dan nudge kuat mulai di ±39,1% dari jendela. Itu agresif untuk model 256K dan tidak diskalakan per model.
2. **Rekomendasi utama (kandidat B, "seimbang"):** pakai batas **persentase per model** — `modelMinLimits: 30%` (76.800 token) dan `modelMaxLimits: 60%` (153.600 token) untuk `opencode/tinsel-alpha-free`, `nudgeFrequency: 3`, `iterationNudgeThreshold: 10`, `nudgeForce: "soft"`, `summaryBuffer: true`, `turnProtection` aktif 3 turn, `purgeErrors.turns: 6`, `protectTags: true`, `protectUserMessages: false`, `mode: "range"`. Detail dan alasan per kunci ada di §5.
3. **Jangan naikkan threshold sampai 75% hanya karena "ruang masih ada".** Bukti primer menunjukkan kualitas penggunaan konteks menurun di bagian tengah konteks panjang jauh sebelum jendela penuh (Liu et al., 2023), sehingga kompresi lebih awal — tetapi tidak terlalu dini — adalah titik tengah yang masuk akal; biaya sebaliknya adalah cache miss karena pruning mengubah prefix pesan (README DCP, bagian *Impact on Prompt Caching*).
4. **Keputusan akhir harus dari pengukuran sendiri**, bukan dari dokumen ini: jalankan protokol A/B di §7 (default vs kandidat) pada baterai tugas tetap, lalu pilih berdasarkan token per tugas sukses dan tingkat keberhasilan.

## 1. Konteks terukur saat ini

Fakta dari konfigurasi dan paket terpasang di mesin ini:

| Fakta | Bukti |
|---|---|
| Plugin aktif adalah `@tarquinen/opencode-dcp@3.2.0` (terkunci versi, bukan `@latest`) | `/home/hype/.config/opencode/opencode.json:691` |
| `dcp.jsonc` global hanya berisi `$schema` ke `https://raw.githubusercontent.com/Opencode-DCP/opencode-dynamic-context-pruning/master/dcp.schema.json`; tidak ada override pengguna | `/home/hype/.config/opencode/dcp.jsonc:1-3` |
| OpenCode `compaction.auto: true` | `/home/hype/.config/opencode/opencode.json:683-685` |
| Repo ini tidak punya `dcp.jsonc` proyek; urutan pencarian config adalah global → `$OPENCODE_CONFIG_DIR` → proyek `.opencode/dcp.jsonc`, proyek menimpa global | README paket baris 55-61; `lib/config.ts:738-776` |
| Nama paket, versi 3.2.0, repo upstream `Opencode-DCP/opencode-dynamic-context-pruning`, lisensi AGPL-3.0-or-later | `package.json:3-4,49-58`; README baris 237-239 |

Karena `dcp.jsonc` kosong dari override, seluruh perilaku mengikuti default di `lib/config.ts:689-713` dan skema upstream (lihat §2 dan §4).

## 2. Cara kerja DCP 3.2.0 (fakta dari source + README)

### 2.1 Compress: dua mode, default `range`

- Compress adalah tool yang diekspos ke model untuk mengganti konten percakapan yang sudah tertutup/ basi dengan ringkasan teknis; riwayat sesi asli tidak diubah — DCP mengganti konten ter-prune dengan placeholder sebelum request dikirim ke LLM. Berbeda dengan compaction OpenCode yang statis saat sesi mencapai maksimum, compress dipilih model berdasarkan penyelesaian tugas dan hanya menyasar pesan tertentu. (README baris 32-36)
- Mode `range` (default) memampatkan rentang berurutan menjadi satu blok ringkasan yang dapat bertingkat (nested) bila tumpang tindih dengan kompresi sebelumnya; mode `message` (eksperimental) memampatkan pesan individual secara bedah. (README baris 38-43; skema upstream kunci `compress.mode`)
- Prompt bawaan mode range menuntut ringkasan **exhaustive tetapi lean**: tangkap path file, signature fungsi, keputusan, constraint, temuan kunci; kutip verbatim pesan user yang pendek; buang percobaan gagal dan output tool verbose; placeholder blok terkompresi sebelumnya (`@bN@`) wajib muncul tepat satu kali bila rentangnya termasuk, dan dilarang mengarang placeholder di luar rentang. (`lib/prompts/compress-range.ts:8-67`)

### 2.2 Strategi otomatis

- **Deduplication** (default aktif): tool call dengan nama tool + parameter ternormalisasi yang sama dikelompokkan; hanya kemunculan terbaru yang dipertahankan, sisanya di-prune. Dihitung ulang saat compress berjalan agar dampak cache terkonsentrasi bersamaan dengan kompresi. (`lib/strategies/deduplication.ts:40-81`; README baris 45-47)
- **Purge errors** (default aktif, `turns: 4`): input dari tool call yang error di-prune setelah melewati ambang turn; menurut README, pesan errornya dipertahankan, hanya konten input yang berpotensi besar yang dibuang. (`lib/strategies/purge-errors.ts:41-73`; README baris 49-51)
- Keduanya membaca `protectedTools` khusus strategi dan `protectedFilePatterns` global sebelum mem-prune. (`lib/strategies/deduplication.ts:38,50-60`; `lib/strategies/purge-errors.ts:41,52-62`)

### 2.3 Yang selalu dilindungi

- Daftar default tool yang tidak pernah di-prune: `task`, `skill`, `todowrite`, `todoread`, `compress`, `batch`, `plan_enter`, `plan_exit`, `write`, `edit`. (`lib/config.ts:88-99`; README baris 211-216)
- Untuk tool `compress`, output tool yang selesai dari `task`, `skill`, `todowrite`, `todoread` (default `compress.protectedTools`) **ditambahkan verbatim** ke akhir ringkasan. (`lib/config.ts:101,699`; `lib/compress/protected-content.ts:106-202`; README baris 218)
- `protectUserMessages` (default `false`): bila aktif, teks pesan user dari rentang yang dikompresi ditambahkan verbatim ke ringkasan (`lib/compress/protected-content.ts:12-50`), tetapi README memperingatkan prompt besar hasil copy-paste tidak akan pernah terkompresi hilang (README baris 43).
- `protectTags` (default `false`): teks di antara `<protect>...</protect>` pada pesan user dipertahankan verbatim di ringkasan (`lib/compress/protected-content.ts:52-104`).

### 2.4 Mekanisme threshold dan nudge

- `minContextLimit` adalah threshold lunak bawah: di bawahnya reminder turn/iteration mati; di atasnya aktif. `maxContextLimit` adalah threshold lunak atas: di atasnya DCP terus menyuntikkan nudge kompresi kuat dengan frekuensi `nudgeFrequency` (1 = setiap fetch, 5 = setiap fetch ke-5). (Skema upstream kunci `compress.minContextLimit`/`maxContextLimit`/`nudgeFrequency`; README baris 127-148)
- Nilai boleh angka absolut atau string `"X%"` dari jendela konteks model; override per model lewat `modelMaxLimits`/`modelMinLimits` berkunci persis `providerID/modelID` dan menang atas nilai global. (`lib/config.ts:30-33`; `lib/messages/inject/utils.ts:87-130`)
- Konversi persen: `round((clampedPercent/100) * modelContextLimit)`, persen di-clamp 0-100; bila limit konteks model tidak diketahui plugin, nilai persen menjadi `undefined` — yang membuat `overMinLimit` selalu true dan `overMaxLimit` selalu false (nudge kuat berbasis batas atas mati). (`lib/messages/inject/utils.ts:94-115,149-163`)
- `summaryBuffer` (default `true`): token ringkasan aktif ditambahkan ke batas atas efektif, sehingga setelah kompresi nudge tidak langsung menyala lagi hanya karena ringkasan itu sendiri. (`lib/messages/inject/utils.ts:139-152`)
- `nudgeForce`: `strong` menjangkarkan nudge turn pada pesan user (lebih mungkin memicu kompresi setelah pesan user); `soft` menjangkarkan pada pesan asisten. (`lib/messages/inject/utils.ts:271-288`; skema upstream)
- `iterationNudgeThreshold` (default 15): jumlah pesan sejak pesan user terakhir sebelum reminder iterasi ditambahkan. (`lib/messages/inject/utils.ts:41-43`; skema upstream)

### 2.5 Dampak cache dan interaksi compaction

- Provider LLM me-cache prompt berdasarkan pencocokan prefix persis; pruning mengubah pesan sehingga cache prefix invalid dari titik itu ke depan. Trade-off: konteks lebih kecil, tetapi potensi cache miss naik; tidak berdampak pada billing per-request atau harga token seragam. (README baris 220-230)
- OpenCode `compaction` resmi mengontrol compaction otomatis: `auto`, `keep.tokens` (konteks terakhir yang dipertahankan) dan `buffer` (porsi jendela yang dijaga bebas sebelum compaction otomatis mulai). (Dokumentasi resmi OpenCode, halaman Config bagian *Compaction*: https://opencode.ai/docs/config/)
- Karena di mesin ini hanya `compaction.auto: true` yang disetel, `keep`/`buffer` compaction mengikuti default OpenCode yang tidak diverifikasi di dokumen ini. Posisi yang direkomendasikan: biarkan `auto: true` sebagai jaring pengaman terakhir, dan buat threshold DCP cukup di bawah jendela agar DCP (yang bedah per rentang) bekerja lebih dulu daripada compaction statis satu sesi penuh (README baris 36).

## 3. Bukti pendukung eksternal (primer)

Dua paper ini bukan bukti tentang DCP secara spesifik; keduanya memberi alasan struktural mengapa kompresi dini yang terjadwal lebih baik daripada menunggu jendela penuh, dan mengapa ringkasan harus menjaga semantik.

- **Lost in the Middle (Liu et al., 2023; TACL 2023).** Pada tugas QA multi-dokumen dan key-value retrieval, performa model sering tertinggi ketika informasi relevan di awal atau akhir konteks dan menurun signifikan ketika informasi berada di tengah konteks panjang — bahkan pada model yang secara eksplisit long-context. Implikasi untuk DCP: daftar "hal yang dilindungi" (tugas asli, error aktif, file aktif) sebaiknya dekat dengan titik generasi (akhir konteks), dan material basi di tengah adalah kandidat kompresi pertama. Sumber: https://arxiv.org/abs/2307.03172
- **LLMLingua (Jiang et al., 2023; EMNLP 2023).** Kompresi prompt coarse-to-fine dengan *budget controller* menjaga integritas semantik pada rasio kompresi tinggi; pada empat dataset dilaporkan kompresi hingga 20× dengan sedikit penurunan performa. Implikasi terbatas: prinsip "kompresi harus beranggaran dan menjaga semantik" terbukti pada prompt statis, **bukan** bukti langsung untuk riwayat percakapan agent — jangan pakai angka 20× sebagai target DCP. Sumber: https://arxiv.org/abs/2310.05736

Keterbatasan riset ini: upstream GitHub (issues/PR/rilis) tidak dapat diverifikasi dari sesi ini karena subagent riset gagal oleh limit layanan dan deep research berbayar TinyFish gagal oleh saldo $0; klaim yang bergantung pada diskusi upstream ditandai "belum terverifikasi" di §8. Klaim konfigurasi di dokumen ini bersumber dari source terpasang 3.2.0 + skema upstream + README, yang merupakan sumber primer untuk perilaku versi ini.

## 4. Analisis threshold untuk jendela 256K

Default absolut upstream dirancang generik; README sendiri menyarankan menurunkan limit bila jendela model lebih kecil (README baris 64) — kebalikannya juga berlaku: untuk jendela besar, angka absolut membuat DCP menekan kompresi sangat dini. Konversi untuk 256.000 token:

| Profil | min (reminder mulai) | max (nudge kuat mulai) | Karakter |
|---|---|---|---|
| Default saat ini | 50.000 (19,5%) | 100.000 (39,1%) | Sangat hemat token; paling sering kompresi → paling sering cache invalid; cocok bila biaya token dominan |
| A — "Hemat terkalibrasi" | 20% = 51.200 | 40% = 102.400 | Praktis identik dengan default, tetapi diskalakan per model sehingga perilaku stabil lintas model |
| B — "Seimbang" (direkomendasikan) | 30% = 76.800 | 60% = 153.600 | Kompresi terjadwal di tengah sesi panjang; lebih sedikit interrupsi cache; tetap jauh dari dinding 256K |
| C — "Lapang" | 40% = 102.400 | 75% = 192.000 | Selaras heuristik "trim di 75%" (skill context-engineering); risiko lost-in-the-middle dan satu kompresi raksasa di akhir lebih tinggi |

Catatan mekanika yang memengaruhi pilihan (fakta source, §2.4):

- `maxContextLimit` efektif = nilai ter-resolve **+ token summary aktif** bila `summaryBuffer: true`. Pada profil B, setelah beberapa kompresi, batas nudge kuat bergeser naik sejumlah token ringkasan — perilaku yang disengaja agar tidak terjadi loop nudge.
- Persen hanya bekerja bila plugin mengetahui limit konteks model; untuk model dengan limit terdaftar (konteks sesi ini 256K) aman, tetapi bila suatu model tidak terdaftar, nudge batas atas mati senyap (§2.4). Karena itu profil persen perlu diverifikasi sekali per model baru lewat `/dcp` (README baris 187-190).
- `nudgeFrequency` mengendalikan seberapa sering nudge batas atas disuntikkan; nilai kecil = tekanan lebih sering (1 = setiap fetch), nilai besar = lebih jarang. Menggabungkan max yang lebih tinggi dengan frekuensi lebih kecil (3) memberi tekanan stabil tanpa kompresi panik di ujung.

## 5. Rekomendasi konfigurasi

### 5.1 Kandidat B (seimbang) — rekomendasi utama

Tulis ke `/home/hype/.config/opencode/dcp.jsonc` global (atau `.opencode/dcp.jsonc` proyek bila ingin khusus repo), lalu **restart OpenCode** (README baris 61):

```jsonc
{
  "$schema": "https://raw.githubusercontent.com/Opencode-DCP/opencode-dynamic-context-pruning/master/dcp.schema.json",
  "compress": {
    "mode": "range",
    "summaryBuffer": true,
    "modelMinLimits": { "opencode/tinsel-alpha-free": "30%" },
    "modelMaxLimits": { "opencode/tinsel-alpha-free": "60%" },
    "nudgeFrequency": 3,
    "iterationNudgeThreshold": 10,
    "nudgeForce": "soft",
    "protectTags": true,
    "protectUserMessages": false
  },
  "turnProtection": { "enabled": true, "turns": 3 },
  "strategies": {
    "deduplication": { "enabled": true },
    "purgeErrors": { "enabled": true, "turns": 6 }
  },
  "protectedFilePatterns": ["**/AGENTS.md", "**/codemap.md"]
}
```

Alasan per kunci (rekomendasi, bukan fakta):

| Kunci | Nilai | Alasan dan trade-off |
|---|---|---|
| `compress.mode` | `"range"` | Mode default yang stabil; `message` masih eksperimental (README baris 41). Bertingkat alami lewat nesting ringkasan. |
| `modelMinLimits`/`modelMaxLimits` | `"30%"` / `"60%"` | Diskalakan ke jendela 256K (76.800 / 153.600); per model agar tidak mengganggu model kecil lain di mesin yang sama. |
| `nudgeFrequency` | `3` | Tekanan nudge lebih konsisten dari default 5 tanpa memicu setiap fetch. |
| `iterationNudgeThreshold` | `10` | Sesi coding panjang sering berjalan >15 pesan tool tanpa pesan user baru; reminder lebih dini mencegah akumulasi output tool basi. |
| `nudgeForce` | `"soft"` | Pertahankan default; naikkan ke `"strong"` hanya bila observasi menunjukkan model mengabaikan nudge soft (cek lewat `/dcp` apakah sesi rutin menembus max tanpa panggilan compress). |
| `summaryBuffer` | `true` | Pertahankan default; mencegah nudge berulang hanya karena token ringkasan aktif (source §2.4). |
| `protectTags` | `true` | Murah dan selektif: bungkus hanya constraint keras dengan `<protect>...</protect>` agar dipertahankan verbatim; jangan dipakai untuk seluruh prompt. |
| `protectUserMessages` | `false` | Prompt compress-range sudah mewajibkan kutipan intent user (source §2.1); mengaktifkan ini membekukan prompt copy-paste besar selamanya. |
| `turnProtection` | `enabled: true, turns: 3` | Melindungi output tool 3 turn terakhir dari pruning; menutup celah "file yang baru saja dibaca langsung terbuang" pada loop edit yang rapat. |
| `purgeErrors.turns` | `6` | Input error dipertahankan 2 turn lebih lama dari default — debugging aktif jarang selesai dalam 4 turn; biayanya kecil karena hanya input tool error. |
| `protectedFilePatterns` | dua pattern sempit | Melindungi pembacaan `AGENTS.md`/`codemap.md` dari dedup/purge/compress. Sengaja sempit: pattern lebar (mis. semua `**/*.md`) mengalahkan tujuan pruning. |
| `experimental.allowSubAgents` | `false` (default) | Default saja: output subagent yang selesai sudah dialirkan ke ringkasan induk sebagai protected tool; mengaktifkan fetch sesi subagent penuh menambah biaya dan varians. |
| `experimental.customPrompts` | `false` (default) | Aktifkan hanya sebagai eksperimen terisolasi untuk menajamkan prompt nudge; override dihapus untuk reset (README baris 203-209). |
| `manualMode` | `false` (default) | Manual mode menghilangkan pengelolaan otonom; hanya berguna untuk reproducible research, bukan pemakaian harian. |

### 5.2 Alternatif satu-baris

- Bila biaya token adalah keluhan utama dan kualitas tugas sudah baik pada default: pakai profil A (`20%`/`40%`) — perilaku setara default saat ini tetapi akan tetap benar bila model diganti.
- Bila cache hit rate provider tinggi dan tugas jarang melebihi 150K: profil C (`40%`/`75%`) dapat diuji, dengan kewaspadaan lost-in-the-middle (§3).

### 5.3 Hal yang sengaja tidak diubah

- `compaction.auto: true` di `opencode.json` dibiarkan sebagai pengaman (docs resmi OpenCode, §2.5).
- `compress.protectedTools` dibiarkan default (`task`, `skill`, `todowrite`, `todoread`); menambah tool di sini menempelkan output verbatim ke setiap ringkasan yang relevan dan dapat menggembungkan summaryBuffer.
- `showCompression: false` dipertahankan untuk hemat token; nyalakan sementara (`true`) hanya selama evaluasi §7 untuk mengaudit isi ringkasan.

## 6. Playbook operasional memakai tool compress

Rekomendasi perilaku model (bukan setting), konsisten dengan prompt bawaan dan skill context-engineering:

1. **Kompresi di batas tugas tertutup**, bukan di tengah debugging aktif: setelah sub-rencana selesai, setelah percobaan gagal ditinggalkan, sebelum berpindah fitur. Ini sejalan dengan desain DCP (README baris 36) dan aturan "fresh session aman di batas tugas" pada skill context-engineering.
2. **Lindungi sampai akhir:** definisi tugas asli + constraint keras, pesan error/test yang sedang aktif, versi file yang sedang diedit. Tiga hal ini terakhir dikompresi, tidak pernah lebih dulu.
3. **Potong yang basi lebih dulu:** output tool verbose, listing panjang, percobaan gagal yang sudah disimpulkan (simpan kesimpulannya), draf kode yang sudah tergantikan. Compress-before-drop: ringkas dulu, jangan buang mentah.
4. **Batch rentang independen dalam satu panggilan** `compress` (prompt range: *Batching*), dan sertakan setiap placeholder `@bN@` dari rentang terpilih tepat satu kali; jangan mengarang ID.
5. **Posisi untuk recency:** constraint keras yang harus selalu dekat titik generasi ditulis ulang sebagai teks user/asisten terbaru bila perlu — jangan hanya mengandalkan ringkasan lama di tengah konteks (implikasi lost-in-the-middle, §3).
6. **Mulai merapikan di ±60–75%**, jangan menunggu 100%: pada titik itu kualitas atensi sudah menurun dan satu kompresi darurat besar justru paling berisiko menghilangkan detail.

## 7. Protokol evaluasi (pilih profil berdasarkan data)

1. Siapkan 6–10 tugas tetap yang panjang (mis. bugfix multi-file, refactor, riset + tulis dokumen) dengan kriteria selesai yang dapat diperiksa.
2. Jalankan tiap tugas pada tiga lengan: **Default**, **A (20/40)**, **B (30/60)**. Satu sesi baru per tugas per lengan; restart OpenCode antar perubahan config.
3. Ukur per tugas: total token input sesi, jumlah panggilan compress, pangsa token ringkasan, rasio cache-read bila provider melaporkannya, jumlah pembacaan ulang file yang sama (proxy kehilangan konteks), dan lulus/gagal kriteria selesai.
4. Aturan keputusan yang disarankan: pilih B bila tingkat sukses tidak lebih buruk dari Default dan token per tugas sukses lebih rendah **atau** pembacaan ulang berkurang material; pilih A bila biaya token mendominasi dan sukses setara. Jangan pilih profil hanya dari "terasa lebih pintar".
5. Selama evaluasi nyalakan `compress.showCompression: true` dan/atau `debug: true` untuk mengaudit ringkasan, lalu matikan lagi sesudahnya.

## 8. Risiko dan hal yang belum terverifikasi

- **Belum terverifikasi:** diskusi issues/PR/rilis upstream (mis. pengalaman komunitas soal `message` mode, regresi versi, tuning `strong`), karena saluran riset eksternal sesi ini terbatas (§3). Sebelum mengunci config jangka panjang, cek ulang repo upstream.
- **Belum terverifikasi:** nilai default `compaction.keep.tokens` dan `compaction.buffer` OpenCode pada build terpasang; dokumen resmi hanya menunjukkan bentuk fieldnya.
- Mode `message` berlabel eksperimental di README dan skema; perlakukan sebagai jalur riset terpisah, bukan pengganti produksi mode `range` tanpa evaluasi §7.
- Semantik `turnProtection` di dokumen ini mengikuti deskripsi skema upstream ("protect recent tool outputs from being pruned"); implementasi state-nya tidak dibaca baris-per-baris dalam riset ini.
- Persen pada limit bergantung plugin mengetahui limit konteks model; model tanpa limit terdaftar membuat nudge batas atas mati (§2.4). Verifikasi per model baru lewat panel `/dcp`.
- Setiap kompresi menukar token dengan cache miss (§2.5); pada provider ber-cache mahal, profil yang lebih lapang (B/C) relatif lebih menguntungkan, pada provider per-request profil hemat (A) lebih aman. Harga aktual provider sesi ini tidak diverifikasi.

## Sumber

Primer — paket terpasang (versi aktif di mesin ini):

- README `@tarquinen/opencode-dcp@3.2.0`: `/home/hype/.cache/opencode/npm/@tarquinen/opencode-dcp@3.2.0/1793094764940/node_modules/@tarquinen/opencode-dcp/README.md` (baris 32-51 cara kerja; 55-64 pencarian config; 117-179 default; 211-218 protected tools; 220-230 caching)
- `package.json` paket yang sama (baris 3-4, 49-58); `lib/config.ts` (baris 88-101 daftar protected; 689-713 default; 738-776 urutan config)
- `lib/messages/inject/utils.ts` (baris 87-163 resolusi limit persen dan summaryBuffer; 271-288 nudgeForce)
- `lib/strategies/deduplication.ts` (baris 40-81); `lib/strategies/purge-errors.ts` (baris 41-73)
- `lib/compress/protected-content.ts` (baris 12-50 user verbatim; 52-104 protect tags; 106-202 protected tools)
- `lib/prompts/compress-range.ts` (baris 8-67)
- Konfigurasi mesin: `/home/hype/.config/opencode/dcp.jsonc:1-3`; `/home/hype/.config/opencode/opencode.json:683-691`

Primer — eksternal:

- Skema upstream DCP: https://raw.githubusercontent.com/Opencode-DCP/opencode-dynamic-context-pruning/master/dcp.schema.json
- Dokumentasi resmi OpenCode (Config, bagian Compaction & Plugins): https://opencode.ai/docs/config/
- Liu et al. (2023), *Lost in the Middle: How Language Models Use Long Contexts*, TACL/arXiv:2307.03172: https://arxiv.org/abs/2307.03172
- Jiang et al. (2023), *LLMLingua: Compressing Prompts for Accelerated Inference of Large Language Models*, EMNLP/arXiv:2310.05736: https://arxiv.org/abs/2310.05736

Konvensi penamaan mengikuti catatan riset yang sudah ada di folder ini (`2026-11-29-prior-art-open-source.md`, `2026-11-29-proprietary-prior-art.md`).
