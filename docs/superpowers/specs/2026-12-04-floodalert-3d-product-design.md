# Desain: Produk 3D FLOODALERT — konsol meja + probe sensor 4-level

Tanggal: 2026-12-04 (revisi 2026-12-05 setelah builder check)
Status: menunggu persetujuan pengguna

## Tujuan

Mengubah FLOODALERT dari rangkaian di atas meja menjadi produk fisik yang bisa
dicetak, dirakit, dan dipresentasikan: enclosure konsol dengan panel depan
(LCD 2004, empat LED, buzzer, branding), tata letak internal untuk ESP32 dan
dua papan buatan tangan, serta probe sensor empat elektroda sebagai part
terpisah yang dikaitkan ke bibir tangki demo.

Hasil akhir harus berupa geometri parametrik yang bisa diedit, bukan gambar.
Deliverable utama: sumber OpenSCAD, STL siap cetak, render delapan sudut,
gambar teknik berdimensi, dan STEP bila toolchain B-rep berhasil dijalankan.

## Keputusan yang disetujui

- **Arsitektur Opsi 1**: konsol meja, panel depan miring 12°, bezel terpisah.
- **Probe sensor** dicelup vertikal dan dikaitkan ke bibir tangki demo, bukan
  dipasang di dinding saluran.
- **Target hardware 4-level**: empat input GPIO32–35, empat LED, papan
  antarmuka empat transistor, buzzer, LCD 2004 I²C, daya USB 5 V.
- Firmware 4-level **tidak** disentuh di pekerjaan ini; migrasi firmware punya
  rencana sendiri (`docs/superpowers/plans/2026-12-01-floodalert-4level-migration.md`)
  dan masih menunggu bukti pengukuran.

## Batasan yang mengikat

- Semua ukuran absolut **belum diukur**. Angka di dokumen ini provisional:
  berasal dari dimensi datasheet umum dan rasio foto, dan wajib diverifikasi
  jangka sorong sebelum cetak. Setiap angka masuk `params.csv` dengan kolom
  `nilai_terukur` kosong sampai diisi kelompok.
- Repo menolak `*.stl` yang di-commit (`.gitignore`), jadi STL dihasilkan ke
  `hardware/enclosure/build/` dan tidak masuk git. Render PNG dan SVG boleh
  di-commit karena bukan artefak cetak.
- `tests/repo/hygiene.test.js` memindai semua berkas teks kecuali
  `docs/superpowers`, `.github`, dan `tests/repo`. Berkas baru di
  `hardware/enclosure/` dan `docs/product/` tidak boleh memuat token proyek
  pendahulu yang dijaga tes. Jangan menulis nama komponen lama itu di berkas
  baru.
- LCD wajib 2004 I²C. LCD paralel 16 pin adalah gate stop; tidak ada varian
  firmware kedua.
- Tidak ada klaim tahan air, IP, atau keselamatan listrik dari model 3D.
- Tidak ada CAD terpasang di mesin ini (OpenSCAD, Blender, FreeCAD tidak ada).
  Toolchain harus portable tanpa root. Render yang dihasilkan adalah render
  studio teknis, bukan fotoreal.
- Lingkungan kerja: WSL, RAM total 3 GB, `/tmp` 1,8 GB. Render harus dibuat
  dengan anggaran memori rendah dan jumlah sampel kecil.

## Non-goal dan anti-goal

- Non-goal: firmware, API, MQTT, OTA, RAB proposal, kalibrasi, dan pengukuran
  listrik. Semua itu milik pekerjaan lain atau hardware gate.
- Anti-goal: enclosure yang hanya cantik tetapi komponen tidak muat; part
  melayang; render yang menyiratkan perangkat tahan cuaca; mengganti sensor
  konduktivitas dengan ultrasonik atau pelampung; menambah komponen yang tidak
  ada di foto; mengisi placeholder proposal.

## Pendekatan yang dipertimbangkan

1. **Konsol meja, panel miring 12°, bezel terpisah** — dipilih. Paling terbaca
   saat demo, bezel menyelesaikan dua masalah sekaligus: permukaan depan rapi
   dan bodi bisa dicetak tanpa support.
2. **Kotak datar (flat-front)** — paling murah dan paling toleran terhadap
   dimensi LCD yang belum diukur, tetapi LCD terlalu rendah saat alat di meja
   dan tampilannya seperti kotak proyek.
3. **Dua modul (kotak elektronik + housing sambungan di tangki)** — paling
   mendekati instalasi lapangan, tetapi menambah satu enclosure, satu cetakan,
   dan satu sambungan yang harus dijelaskan di proposal; nilainya kecil untuk
   demo tangki.

Ketiganya memakai probe dan braket yang sama; yang berbeda hanya arsitektur
kotak. Opsi 1 dipilih karena keterbacaan panel paling menentukan saat ujian.

## Arsitektur produk

### Daftar part cetak

| # | Part | Fungsi | Orientasi cetak |
|---|------|--------|-----------------|
| 1 | `body` | bak 5 sisi: lantai, dua dinding samping, atap, dinding belakang; muka depan terbuka dengan rim miring 12° | lantai di meja |
| 2 | `front_bezel` | bingkai muka 12°, jendela LCD, strip output (buzzer + 4 LED), branding, dudukan LCD dan papan output di sisi dalam | muka belakang di meja |
| 3 | `rear_panel` | penutup belakang 3 mm, slot ventilasi menghadap bawah, lubang gland, alur gasket, 4 sekrup | sisi luar di meja |
| 4 | `board_tray` | alas lepas: empat standoff ESP32 + dua tiang papan antarmuka; bisa diangkat keluar sebagai satu unit | datar |
| 5 | `probe_frame` | rangka probe: pocket PCB, empat rusuk pemisah jalur, kait bibir tangki, cap kabel, strain relief | punggung di meja |

Lima part. Tidak ada part dekoratif terpisah; branding dicetak sebagai recess
di bezel. Tidak ada penutup akses USB terpisah (lihat bagian akses).

### Geometri nominal

Semua mm. Sumbu: X lebar, Y kedalaman (muka depan di Y=0), Z tinggi.

| Parameter | Nilai | Catatan |
|---|---|---|
| `body_w` | 170 | luar |
| `body_h` | 140 | tinggi muka depan |
| `body_d` | 65 | kedalaman di lantai; menyusut ke atas karena miring 12° |
| `tilt` | 12° | kemiringan muka depan |
| `wall` | 2,4 | dinding dan lantai |
| `bezel_w` / `bezel_h` | 176 / 148 | overhang 3 mm kiri-kanan, 4 mm atas-bawah |
| `bezel_t` | 4 | tebal pelat muka |
| `lcd_pcb` | 98 × 60 | 2004 standar, provisional |
| `lcd_window` | 78 × 28 | area tampilan 76 × 25,2 + 1 mm tiap sisi |
| `lcd_depth` | 14 | PCB + header + backpack I²C |
| `outboard` | 80 × 33 | papan output dari foto: buzzer + 4 LED + 4 resistor |
| `led_pitch` | 14 | jarak LED di papan output, provisional dari rasio foto |
| `led_hole` | 5,2 | LED 5 mm + clearance |
| `buzzer_d` | 12,2 | modul bulat di papan output |
| `usb_pocket` | 22 × 16 × 3 | recess akses di dinding kanan |
| `gland_d` | 12,5 | PG7 |
| `stand_h` | 10 | tinggi standoff ESP32 dari lantai |
| `clearance` | 0,35 | toleransi cetak, sama dengan params lama |

Kedalaman bebas di ketinggian LCD (z ≈ 100) adalah
`65 − 100·tan 12° − 4 ≈ 39,7 mm`. LCD 14 mm menyisakan ± 25 mm untuk kabel dan
papan. Di atap tersisa ± 30 mm luar / 25 mm dalam: cukup untuk aliran udara,
tidak untuk komponen.

### Tata letak internal

- **LCD** menempel di sisi dalam bezel lewat empat standoff M3; modul masuk
  dari rongga belakang. Jendela bezel tidak menutupi PCB, hanya area tampilan.
- **Papan output** (80 × 33) menempel di sisi dalam bezel, 8 mm di belakang
  pelat, di bawah jendela LCD. Buzzer ada di papan itu sendiri (bukan part
  terpisah di bezel), di ujung kiri; empat LED berjajar di kanannya. Dudukan
  papan memakai lubang slot ± 2 mm pada dua sumbu supaya LED dan buzzer
  buatan tangan bisa disejajarkan dengan lubang bezel.
- **ESP32 DevKit V1 30-pin** tidur di `board_tray` dengan empat standoff 10 mm;
  port USB dan tombol EN/BOOT menghadap dinding kanan.
- **Papan antarmuka** (70 × 35, empat transistor TO-92) berdiri di ujung kanan
  `board_tray` dengan dua tiang 10 mm, memberi ruang sambungan solder di sisi
  bawah papan. Kedua papan elektronik ikut terangkat saat tray dilepas.
- **Papan output** tetap di bezel karena harus sejajar lubang panel; harness
  antara tray dan bezel diberi service loop 80 mm agar tray bisa ditarik.
- **Kabel sensor** masuk lewat gland di panel belakang bawah, lalu naik di
  saluran kiri dengan dua jangkar zip tie sebelum mencapai papan antarmuka.

Koreksi dari builder check: di draf pertama papan antarmuka diletakkan di panel
belakang dan buzzer di bezel. Keduanya salah terhadap foto dan menyulitkan
servis; sekarang papan antarmuka ikut tray dan buzzer tetap di papan output.

### Panel depan

Urutan dari atas: branding `FLOODALERT` (recess 0,6 mm, tinggi huruf 6 mm),
jendela LCD, lalu satu strip output di bawahnya. Strip itu memuat grille
buzzer di kiri dan empat lubang LED di kanan, dengan label `L1`–`L4` tercetak
di bawah tiap lubang. Warna LED mengikuti foto: bening, kuning, hijau, merah.
Firmware menentukan arti warna; bezel hanya menyediakan lubang dan label.

Sekrup bezel dipasang dari dalam (empat boss di punggung bezel), jadi muka
depan tidak menampilkan sekrup.

### Akses dan servis

- **Panel belakang** dilepas dengan empat sekrup M3; bukaan belakang
  (165 × 133) cukup untuk mengeluarkan LCD 98 × 60 dan tray.
- **USB dan tombol** dijangkau lewat pocket 22 × 16 × 3 mm di dinding kanan:
  cutout USB 13 × 7 mm dan dua pinhole Ø3 untuk EN/BOOT. Pocket dibuat recess
  tanpa penutup terpisah supaya tidak ada part yang hilang saat flashing dan
  tidak ada risiko salah sejajar.
- **Gland** PG7 dengan relief tarik internal; kabel tidak boleh menarik
  langsung solder pad.
- **Gasket** EPDM 1,5 mm opsional di alur panel belakang; model menyediakan
  alurnya, tetapi tidak ada klaim tahan air.

### Ventilasi dan percikan

Slot ventilasi 2 × 16 mm di panel belakang bagian bawah, menghadap ke bawah,
plus empat louver di dinding kiri di bawah `board_tray`. Di atas louver
dipasang bibir tetes 2 mm. Ini mengurangi percikan masuk, bukan tahan air.
Jangan menulis "waterproof"/"IP" di dokumen mana pun.

### Probe sensor

- PCB 25 × 100 × 1,6 mm; empat jalur tembaga 3 mm, pitch 5 mm, ujung bertangga.
  Ujung jalur adalah titik deteksi; level 1 (air terendah) memakai jalur
  terpanjang.
- `level_z` adalah parameter, diukur dari **dasar PCB**. Dua set nilai yang
  didukung: `[20, 40, 60, 80]` untuk PCB 100 mm (sesuai foto), dan
  `[6, 11, 16, 21]` untuk PCB 45 mm (cocok dengan kolom air 25 mm).
- `probe_frame` adalah rangka terbuka: PCB dijepit di dua sisi, dengan empat
  rusuk 1,4 mm di antara jalur. Sisi depan **dan** belakang terbuka di bawah
  garis air, sehingga jalur balik di sisi belakang (bila ada) tetap basah.
  Ini menggantikan penutup depan berjendela: jendela 3,6 mm pada pitch 5 mm
  hanya menyisakan rusuk 1,4 mm, dan menutup sisi belakang bisa mematikan
  sensor bila bidang balik ikut bekerja.
- Dua via di foto ditafsirkan sebagai penghubung jalur balik bersama di sisi
  belakang; asumsi ini provisional. Rangka terbuka membuat model tetap
  berfungsi untuk kedua tafsiran.
- Kait 12 mm untuk bibir tangki 2 mm plus sekrup penekan M4; tebal bibir nyata
  harus diukur.
- Cap atas memuat gland kabel Ø6, strain relief, dan label level.
- Posisi nominal: dasar PCB 10 mm di atas dasar tangki.

### Instalasi demo

Unit duduk di meja dengan empat kaki karet. Tangki transparan di sebelah kiri,
probe dikaitkan di bibir depannya, kabel 1 m turun dari cap probe, masuk gland
di belakang unit. Render instalasi menampilkan meja, tangki berisi air, unit,
dan kabel — tanpa klaim lingkungan nyata.

## Asumsi dan angka yang harus diukur

| Besaran | Nilai provisional | Sumber | Dampak bila salah |
|---|---|---|---|
| PCB LCD 2004 | 98 × 60 × 1,6 | datasheet umum | bezel dan tata letak internal |
| Jendela tampilan | 76 × 25,2 | datasheet umum | ukuran jendela bezel |
| Pola lubang LCD | 93 × 56, Ø2,5 | datasheet umum | posisi standoff |
| Kedalaman LCD + backpack | 14 | perkiraan dari foto | kedalaman bodi |
| ESP32 DevKit V1 30-pin | 52 × 28 × 12 dengan header | datasheet umum | tray, cutout USB |
| Jarak baris header | 22,86 | standar 0,9 inci | dudukan |
| Papan antarmuka | 70 × 35 | rasio foto | tiang dan ruang solder |
| Papan output | 80 × 33 | rasio foto | dudukan LED dan buzzer |
| Pitch LED di papan output | 14 | rasio foto | lubang bezel |
| Posisi buzzer di papan output | 10 mm dari tepi kiri | rasio foto | grille bezel |
| Probe PCB | 25 × 100 (atau 45) | rasio foto | carrier dan level |
| Tangki demo | 80 × 50 × 30 | `params.csv` lama | tinggi level dan render |
| Ketinggian air maksimum | 25 | asumsi dari tinggi tangki | jumlah level yang bisa dipicu |

Empat ukuran pertama wajib diisi sebelum cetak. Dimensi papan (antarmuka,
output, pitch LED, posisi buzzer) wajib diukur sebelum bezel dicetak. Sisanya
boleh provisional untuk render dan presentasi.

## Toleransi, material, dan cetak

- Material PETG, dinding 2,4 mm, 4 perimeter, infill 25%, nozzle 0,4.
- Clearance lubang 0,35 mm; naikkan 0,1–0,2 mm bila cetak ketat.
- Sekrup M3 self-tapping ke pilot Ø2,6; bila memakai heat-set insert, Ø4,2 × 6.
- `body` dicetak lantai di meja; `front_bezel` punggung di meja; `rear_panel`
  sisi luar di meja; part probe datar. Tidak ada part yang butuh support
  penuh; overhang terbesar 12° dari vertikal.
- Estimasi: bodi ± 10 jam / 130 g, bezel ± 3 jam / 45 g, sisanya ± 4 jam.
  Angka ini estimasi, bukan hasil slicer.
- Semua part muat bed 220 × 220 mm.

## Deliverable

```
hardware/enclosure/
  floodalert_enclosure.scad     # sumber parametrik: body, bezel, rear_panel,
                                # board_tray, probe_frame, assembly(),
                                # exploded(), tampilan teknis
  params.csv                    # diperbarui: nilai nominal + kolom terukur
  validate.py                   # cek bbox/interferensi dari STL (numpy)
  build/                        # STL, gitignored
  README.md                     # cetak, rakit, batasan
docs/product/
  README.md                     # indeks deliverable dan status
  renders/01-isometrik.png ... 08-instalasi.png
  drawings/body.svg, bezel.svg, probe.svg (+ PDF bila konverter ada)
```

Delapan render: isometrik, depan, samping, belakang, exploded, internal,
probe, instalasi. Resolusi 2000 × 1500, latar studio netral, tanpa label
melayang.

## Pipeline produksi

1. **OpenSCAD portable** (AppImage diekstrak, tanpa root) untuk CSG → STL dan
   proyeksi SVG. Bila AppImage gagal dijalankan, fallback: geometri yang sama
   dibangun ulang di Python dan diekspor sebagai STL.
2. **Blender portable** untuk render Cycles CPU, sampel rendah, resolusi
   dibatasi agar muat di RAM 3 GB. Bila gagal, fallback rasterizer Python
   (z-buffer + Phong) dengan hasil yang lebih datar tetapi konsisten.
3. **STEP**: coba FreeCAD portable headless, impor STL lalu ekspor STEP.
   Hasilnya faceted, bukan B-rep murni; bila toolchain tidak jalan, STEP
   dihilangkan dan keterbatasannya ditulis di `docs/product/README.md`.
4. **Validasi**: `validate.py` membaca STL, menghitung bbox tiap part, dan
   memeriksa tabrakan antar komponen terhadap posisi nominal.

## Validasi yang harus lulus

| Cek | Metode | Kriteria |
|---|---|---|
| ESP32 muat | bbox vs rongga | tidak menembus dinding, ≥ 3 mm ke atap |
| LCD muat | bbox vs bukaan belakang | lewat tanpa memutar miring |
| LED sejajar | jarak pusat LED ke pusat lubang | ≤ 0,5 mm setelah slot disetel |
| Buzzer sejajar | pusat buzzer vs pusat grille | ≤ 0,5 mm setelah slot disetel |
| USB terjangkau | sumbu port vs cutout | colokan masuk tanpa menyentuh dinding |
| Kabel sensor | jalur gland ke papan | radius tekuk ≥ 15 mm |
| Papan antarmuka | ruang solder | ≥ 6 mm di belakang papan |
| Panel belakang | bukaan vs LCD | LCD keluar tanpa membongkar bezel |
| Probe | PCB vs rangka | tembaga terekspos dua sisi, PCB tidak bergeser > 0,3 mm |
| Cetak | bbox vs bed | semua part ≤ 220 × 220 |
| Keterbacaan | render depan | label L1–L4 terbaca pada 50% zoom |

## Risiko

- Toolchain CAD tidak ada dan harus diunduh; ukuran unduhan dan RAM bisa
  memaksa fallback yang hasilnya lebih sederhana.
- Dimensi LCD, papan, dan pitch LED belum diukur; bezel bisa salah dan harus
  dicetak ulang.
- Papan buatan tangan tidak presisi; slot LED dan tiang papan harus longgar.
- Probe 100 mm tidak bisa memicu empat level di tangki 30 mm; ini masalah
  percobaan, bukan masalah cetak, dan harus diputuskan sebelum ujian.
- Dua sel 18650 muncul di foto; desain ini mengikuti prompt (USB 5 V) dan
  tidak menyediakan ruang baterai.

## Di luar lingkup

Firmware 4-level, perubahan API/MQTT, kalibrasi ambang, perubahan RAB,
sertifikasi, uji tahan air, dan pengukuran listrik. Semua klaim fisik tetap
menunggu hardware gate di `docs/QUALITY-BAR.md`.
