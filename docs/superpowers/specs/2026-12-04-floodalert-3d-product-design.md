# Desain: Produk 3D FLOODALERT — monitor dinding Rev B + sensor 4-level + dashboard

Tanggal: 2026-12-04 (revisi 2026-12-05 setelah builder check)
Revisi: 2026-12-06 — mengikuti hasil import pemilik
Status: **diimplementasikan sebagai Rev B terimport** (prototipe provisional;
dimensi [PH] masih harus diukur sebelum cetak produksi)
Sumber import: `floodalert-3d-revB.zip` (md5 `ba7e4872f1b0109faae90efebf0bb164`)
dan `floodalert-dashboard.zip` (md5 `8237eccf53b1993c2da56f7df1dc26cc`),
diimpor 2026-12-05 sebagai teks sumber saja — lihat
`hardware/enclosure/cadquery/README-IMPORT.md` dan
`dashboard/IMPORT-NOTES.md`.

> Revisi ini menggantikan isi desain sebelum import (konsol meja miring 12°,
> strip LED horizontal, probe kait bibir tangki, pipeline OpenSCAD/Blender)
> berdasarkan instruksi pemilik: spec mengikuti yang sudah diimpor. Keputusan
> lama itu dicatat di tabel "Yang digantikan oleh import" agar jejaknya tetap
> bisa ditelusuri; geometri yang berlaku adalah CadQuery Rev B di
> `hardware/enclosure/cadquery/`, bukan angka-angka draf lama.

## Tujuan

FLOODALERT sebagai produk fisik terpasang di dinding di atas garis banjir,
dengan sensor ketinggian air 4-level di saluran, enclosure dua cangkang
(152 × 114 × 68 mm) hasil model parametrik CadQuery, dan aplikasi dashboard
terpisah untuk pemantauan jarak jauh. Semua dimensi hanya hidup di satu file
parameter per sumber: `cad/params.py` untuk CadQuery Rev B, `params.csv` →
`floodalert_case.scad` untuk jalur OpenSCAD repo yang tetap ada sebagai
sumber suplemen (lihat "Hubungan dengan jalur OpenSCAD").

## Keputusan yang mengikuti import

- **Rev B menggantikan Rev A dan draf konsol pra-import.** Tata letak muka
  mengikuti model kardus tim: LCD 2004 di kiri, papan indikator diputar 90°
  sehingga empat LED membentuk kolom vertikal di kanan (L1 bawah → L4 atas,
  terbaca seperti pengukur air), buzzer di bawah kolom itu. Enclosure tumbuh
  dari 134 × 124 (Rev A) menjadi 152 × 114 mm untuk tata letak landscape ini.
- **Sensor yang ada dipakai apa adanya.** Strip PCB tembaga 4-level hasil
  etsa tangan tidak diganti; rumah sensor Rev B adalah kit terpisah
  (head/guard/rel) yang menjepit 18 mm atas strip itu. Keputusan probe
  100 mm vs tangki demo dari draf lama **tidak dipakai** — import memakai
  pemasangan rel di dinding saluran dengan penyetelan ±60 mm.
- **Firmware 4-level kini ada** di balik flag build
  `FLOODALERT_MODE_4LEVEL` (ADR-0002, mode default tetap 1-level ADC);
  dashboard live hanya bekerja melawan build itu. ESP32 pada mode 4-level
  hanya membaca GPIO32–35; LED level dan buzzer digerakkan rangkaian
  transistor papan indikator, bukan ESP32.
- **Dashboard adalah aplikasi terpisah** (Vite/React/TypeScript di
  `dashboard/`), bukan bagian firmware. UI resmi perangkat tetap
  `web_ui.h`; dashboard adalah pendamping pemantauan dengan mode demo
  simulator sebagai default yang selalu dilabeli.

## Batasan yang mengikat

- **Import teks saja.** Hanya `cad/*.py`, `docs/*.md`, dan README upstream
  yang masuk repo. Hasil export (STEP ±26 MB, STL ±9 MB, GLB ±39 MB),
  renders, drawings, pipeline render, `node_modules/`, `dist/`, dan
  `package-lock.json` tidak disimpan; semua dihasilkan ulang dari sumber —
  lihat "Deliverable dan pipeline" dan `dashboard/IMPORT-NOTES.md`.
- **Dua sumber dimensi tidak boleh dicampur.** Jalur OpenSCAD repo
  (`params.csv` → `floodalert_case.scad`) dan pohon CadQuery Rev B adalah
  sumber alternatif/suplemen, bukan kasing yang sama. Jangan menyalin angka
  antar-sumber tanpa mengukur bagian nyatanya. Perubahan dimensi di pohon
  CadQuery hanya lewat `cad/params.py`.
- **Estimasi foto [PH] wajib diukur sebelum produksi.** Setiap nilai
  bertanda `[PH]` di `cad/params.py` adalah estimasi dari foto (daftarnya
  di `hardware/enclosure/cadquery/docs/REFERENCE-ANALYSIS.md`). Yang
  wajib diukur termasuk papan indikator (`IB_PCB` 65 × 33), posisi LED/
  buzzer/transistor/resistor, strip sensor (`SENS_PCB` 25 × 105, tanpa
  referensi skala pada foto asalnya), dan ujung jalur tembaga
  (`SENS_TRACE_END`) yang mendefinisikan tinggi alarm.
- **Bukan tahan air teruji.** Semua bukaan menghadap ke bawah, sambungan
  labirin, dan pemasangan di atas garis banjir adalah strategi cipratan
  menurut desain — **bukan IP-rated, belum diuji kemasukan air, dan belum
  disertifikasi keselamatan listrik**. Jangan menulis klaim IP/diuji di
  dokumen mana pun.
- **LCD wajib 2004 I²C.** LCD paralel 16 pin adalah gate stop; tidak ada
  varian firmware kedua (gate perangkat keras di `docs/QUALITY-BAR.md`).
- **Polaritas dan titik sadap 4-level masih VERIFIKASI** sampai pengukuran
  nyata `docs/calibration.md` §7; firmware membaca level digital, tegangan
  pada GPIO wajib ≤3,3 V pada status apa pun.
- **Hygiene:** berkas baru di luar `docs/superpowers/` (termasuk
  `hardware/enclosure/cadquery/` dan `dashboard/`) tidak boleh memuat token
  proyek pendahulu yang dijaga `tests/repo/hygiene.test.js`. Pindaian
  hygiene hanya mencakup ekstensi tertentu (.md `.ino` `.h` `.ini` `.js`
  `.yml` `.csv` `.scad` `.txt` `.example`, plus `CODEOWNERS`); berkas
  `.ts`/`.tsx`/`.py` tidak terpindai, tetapi `.md` di kedua pohon tetap
  wajib bersih token.

## Yang digantikan oleh import

| Draf pra-import (2026-12-04/05) | Hasil import Rev B (berlaku) |
|---|---|
| Konsol meja, muka miring 12°, bezel terpisah (170 × 140 × 65) | Monitor dinding landscape 152 × 114 × 68, dua cangkang terbelah di Y = 34 mm, muka depan datar |
| Strip output horizontal di bawah LCD (buzzer kiri, L1–L4 kanan) | Kolom LED vertikal di kanan LCD (L1 bawah → L4 atas), buzzer di bawah kolom dengan grille 13 lubang |
| Probe rangka terbuka dikaitkan ke bibir tangki demo; keputusan PCB 100 mm vs 45 mm terbuka | Kit sensor rel-dinding FA-300 (head epoksi, guard berlubang, rel ±60 mm); PCB etsa yang ada dipakai apa adanya |
| Sumber utama OpenSCAD + `validate.py` dari STL | Sumber utama CadQuery (`cad/params.py` satu-satunya pemegang angka); jalur OpenSCAD dipertahankan sebagai suplemen |
| Pipeline Blender portable + render 2000 × 1500 | Render three.js upstream (8 view) tidak diimpor; tidak ada `.blend` — GLB adalah format tukar menuju Blender |
| Firmware 4-level "tidak disentuh, menunggu bukti" | Sudah ada di balik `FLOODALERT_MODE_4LEVEL` (ADR-0002); dashboard live bergantung padanya |

## Arsitektur produk (Rev B)

### Daftar part

| Ref | Part | Fungsi |
|---|---|---|
| FA-100 | Front cover | Semua yang dilihat pengguna: jendela LCD (80 × 29 mm, chamfer), kolom LED ø5,4 dengan label level, grille buzzer, label terukir 0,6 mm dengan inlay putih (FA-101) dan cincin aksen cyan (FA-102), kantong lensa opsional |
| FA-110/111 | Clamp bar papan indikator | Papan tanpa lubang pasak: bertumpu pada 4 stop depan, dijepit dua bar vertikal tercetak |
| FA-200 | Rear base | ESP32 pada 4 standoff 6 mm (sisi komponen menghadap pelat belakang), slot lantai 14 × 8,5 mm untuk USB-C, gland PG7 bawah untuk kabel sensor 5-core, 3 ventilasi kondensasi, 2 keyhole + 2 lubang anti-angkat untuk pemasangan dinding |
| FA-301 | Sambungan (joint) | Lidah labirin 1,2 × 3 mm pada base di dalam dinding cover; 4 sekrup M3 × 35 dari depan ke heat-set insert; jumper Dupont dengan service loop antar-cangkang |
| FA-310 | Sensor head | 18 mm atas strip PCB dijepit dan disegel epoksi/silikon netral; boss kabel dengan rusuk strain-relief |
| FA-320 | Sensor guard | Selongsong berlubang, bawah terbuka, melindungi elektroda dari debris; tanda datum L1 tercetak di sisi |
| FA-330/331 | Rel + spacer | Pelat rel 60 × 220 mm, dua slot M4 (±60 mm penyetelan tinggi), 2 spacer; dipasang ke dinding saluran dengan 2 angkur |

Sumber kebenaran part, dimensi, dan BOM terperinci:
`hardware/enclosure/cadquery/docs/DESIGN.md`, `docs/BOM.md`, dan
`cad/parts.py`. Bahan beli (sekrup M3 × 35 + heat-set insert, sekrup
self-tapping M2.5/M3, gland PG7, lensa opsional, kabel 5-core, potting,
rel aluminium/stainless, thumbscrew M4, angkur dinding) mengikuti BOM
upstream; elektronik lama (ESP32 DevKit V1 30-pin, LCD 20×4 + backpack
I²C, papan indikator dan sensor etsa tangan) dipakai apa adanya.

### Tata letak dan sambungan

- LCD duduk pada 4 standoff tercetak (sekrup M2.5 self-tapping) di belakang
  jendela cover; lensa bening 1,5 mm opsional dilem di kantong belakang
  jendela sebagai pelindung cipratan.
- Papan indikator diputar 90° terhadap draf lama: LED membentuk kolom L1
  (bawah, WASPADA) sampai L4 (atas, BAHAYA), label level di kanan tiap LED;
  buzzer menghadap grille 13 lubang di bawah kolom.
- ESP32 di base, port USB-C menghadap bawah menembus slot lantai —
  colokan bisa dipasang tanpa membuka kotak.
- Semua bukaan menghadap bawah; kabel sensor dari bawah membentuk drip
  loop sebelum masuk gland PG7. Ini strategi, bukan rating (lihat Batasan).

### Sensor air (FA-300)

Strip PCB tembaga yang ada dipertahankan; head menyegel sambungan solder
dengan epoksi, guard berlubang membiarkan air masuk dari bawah, rel
memberi penyetelan tinggi ±60 mm. Elektroda tembaga polos diketahui
berkorosi di air banjir dan drift seiring waktu — dicatat sebagai batasan
upstream, bukan alasan mengganti jenis sensor pada pekerjaan ini.

## Dashboard pendamping

Aplikasi React/Vite di `dashboard/` (sumber impor, Node 20+): overview,
pemantauan per-elektroda, alert center, detail perangkat/konektivitas,
grafik tangga riwayat. Mode demo (simulator, selalu dilabeli) adalah
default; mode live memilih alamat perangkat dan mem-poll
`GET /api/status` tiap 2 detik (tanda Delayed >5 dtk, Offline >9 dtk).

Kontrak live adalah bentuk mode 4-level (`device_id`, `online`,
`water_level`, `sensors.level_1..4`, `status`, `timestamp`, `wifi`,
`uptime_s`, `firmware`, `ip` — `dashboard/docs/API-CONTRACT.md`).
Firmware build default 1-level membuat parser dashboard menolak payload
(status error di UI) — itu perilaku kontraktual yang disengaja, bukan
untuk "diperbaiki" menerima bentuk lama tanpa keputusan kontrak.
Dashboard tidak dibangun CI repo dan bukan bagian enam perintah
verifikasi; saat menyentuhnya jalankan skrip di `dashboard/package.json`
(`typecheck`, `test`, `build`) dari folder itu. Perintah dan struktur
lengkap: `dashboard/README.md` dan `dashboard/IMPORT-NOTES.md`.

## Firmware terkait

Mode 4-level aktif hanya dengan `-DFLOODALERT_MODE_4LEVEL` (ADR-0002):
ESP32 membaca empat level digital GPIO32–35 (debounce + histeresis di
`logic4.h`), status menampilkan label NORMAL/WASPADA/SIAGA/SIAGA
TINGGI/BAHAYA, LCD/web/MQTT menampilkan level dari pembacaan itu — LED
dan buzzer tetap milik rangkaian transistor papan. Mode default
1-level (ADC GPIO34, histeresis `SENSOR_ON`/`SENSOR_OFF`, 20 kunci)
tidak berubah. Polaritas input dan titik sadap masih VERIFIKASI sampai
`docs/calibration.md` §7 diisi pengukuran nyata.

## Asumsi yang harus diukur sebelum produksi

Nilai bertanda `[PH]` di `cad/params.py` (estimasi foto) — daftar ukur
resminya di `hardware/enclosure/cadquery/docs/REFERENCE-ANALYSIS.md`.
Kritis sebelum cetak penuh: dimensi dan pola pasak papan indikator serta
posisi LED/buzzer/transistor/resistor di atasnya (skala foto dari LED
Ø5), strip sensor 25 × 105 (foto asal tanpa referensi skala), pusat
jalur dan ujung deteksi tembaga (menentukan tinggi alarm), offset
backpack LCD, dan panjang standoff LED saat penyolderan. Praktik upstream:
cetak potongan tipis area LED/LCD dulu (PLA untuk test-fit) dan tahan
melawan papan nyata sebelum mencetak cover penuh.

## Toleransi, material, dan cetak

Mengikuti `docs/ASSEMBLY-AND-PRINT.md` upstream: ASA (luar ruang) atau
PETG (terlindung), PLA hanya untuk test-fit; nozzle 0,4 mm, layer 0,2 mm,
6 perimeter (2,4 mm), infill gyroid 30%, tanpa support pada orientasi
yang dinyatakan (cover muka depan di bed, base pelat belakang di bed,
sensor guard tegak terbuka ke bawah). Sekrup cover M3 × 35 ke heat-set
insert (lubang Ø4,2); LCD/ESP32 self-tapping M2.5 pada standoff tercetak.
Cover 152 × 34 × 114 dan base 152 × 37 × 114 muat bed 220 × 220 mm.

## Deliverable dan pipeline

Di repo (teks sumber):

```
hardware/enclosure/cadquery/
  README-IMPORT.md            # catatan import + hubungan dengan OpenSCAD
  README.md                   # upstream: struktur, rebuild, views
  cad/{params,geom,parts,build,validate,drawings}.py
  docs/{DESIGN,BOM,ASSEMBLY-AND-PRINT,REFERENCE-ANALYSIS,validation_results}.md
dashboard/                    # aplikasi React/Vite (§ Dashboard pendamping)
```

Dihasilkan ulang bila dibutuhkan (tidak disimpan di repo):

```bash
pip install cadquery==2.8.0
cd hardware/enclosure/cadquery/cad
python3 build.py       # STEP + STL + GLB ke exports/ (~100 dtk)
python3 validate.py    # docs/validation_results.md
python3 drawings.py    # gambar A3 (butuh Node + Playwright)
cd ../render && npm install && python3 views.py && node render.cjs views.json ../renders
```

Runtime CadQuery tidak ada di CI: bila `cadquery`+OCP tidak terpasang,
verifikasi berhenti di syntax check dan dilaporkan NOT RUN — jangan
klaim PASS. Validasi upstream (`cad/validate.py` atas solid nyata):
interferensi tak terduga 0; ESP32, LCD, LED/buzzer, slot USB, jarak
kabel, dan kemampuan cetak dinyatakan PASS pada model — rincian dan
angka jaraknya di `docs/validation_results.md`, bukan bukti fisik.

## Risiko dan batasan yang diketahui

- Semua nilai [PH] bisa salah terhadap papan nyata; cover adalah part
  paling berisiko dan wajib test-fit parsial sebelum cetak penuh.
- Urutan warna LED terpasang (putih, kuning, hijau, merah untuk L1–L4)
  menempatkan hijau pada L3 (S.TINGGI) yang bertentangan dengan bacaan
  umum "hijau = aman"; rekomendasi upstream: pasang ulang sebagai hijau,
  kuning, oranye, merah (atau cyan, kuning, oranye, merah) — enclosure
  tidak berubah.
- Klon ESP32 bervariasi ±1 mm pada pitch lubang dan posisi USB; cocokkan
  dengan gambar sebelum mengandalkan standoff dan slot lantai.
- Sakelar rocker tampak pada satu foto tetapi tidak ada di daftar
  hardware, jadi tidak dimodelkan; lokasinya dicatat di
  `REFERENCE-ANALYSIS.md` bila kelak dipasang.
- Elektroda tembaga polos berkorosi dan drift; pelapisan timah/emas
  membantu tetapi di luar pekerjaan ini.
- Dashboard live hanya cocok dengan build `FLOODALERT_MODE_4LEVEL`;
  terhadap build default ia menampilkan error kontrak (disengaja).

## Di luar lingkup

Perubahan jalur OpenSCAD (`params.csv`/`floodalert_case.scad` tetap
utuh), perubahan firmware di luar ADR-0002, sertifikasi IP/keselamatan
listrik, uji kemasukan air, dan klaim hardware gate. Semua klaim fisik
tetap menunggu hardware gate di `docs/QUALITY-BAR.md` dan pengukuran
`docs/calibration.md`.
