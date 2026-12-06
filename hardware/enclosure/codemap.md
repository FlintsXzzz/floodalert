# hardware/enclosure/
## Responsibility
Folder ini menyimpan desain enclosure (kotak) parametrik untuk perangkat FLOODALERT.
Ruang lingkupnya mencakup badan kotak elektronik, tutup dengan bukaan LCD, lubang
LED, lubang buzzer, jalur kabel sensor, konektor daya, ventilasi, penyangga papan,
serta penanda ruang untuk wadah air transparan di luar kotak.

Folder ini hanya menghasilkan geometri untuk dicetak (3D print). Folder ini tidak
berisi firmware, tidak mengambil keputusan alarm, dan tidak menyimpan hasil cetak:
berkas `*.stl` sengaja tidak disimpan di repositori karena hasilnya bergantung pada
dimensi komponen nyata yang diukur kelompok.

Sumber konteks: `floodalert_case.scad`, `params.csv`, dan `README.md`.
Dua berkas pertama adalah sumber kebenaran untuk parameter dan modul.

## Design
Desain memakai OpenSCAD parametrik. Semua variabel ukuran didefinisikan di bagian
atas `floodalert_case.scad` dan satuan dalam mm. Tidak ada hardcode angka di badan
modul untuk ukuran utama; semuanya memakai variabel tersebut.

Modul yang benar-benar ada (dua modul, keduanya dirender saat berkas dibuka):

- `case()`: badan kotak. Terdiri dari dasar `cube([case_x, case_y, wall])`, dinding
  berongga, dan empat penyangga papan berupa `cylinder` pada sudut dari
  `stand_inset`. Modul ini juga memotong lubang kabel sensor air di sisi kiri
  (`gland_d + clearance`), lubang USB dan jack DC di sisi kanan (`usb_w`, `usb_h`,
  `dc_d`), serta slot ventilasi di dinding belakang (`vent_count`, `vent_gap`,
  `vent_l`, `vent_w`). Wadah air ditandai sebagai geometri transparan dengan
  operator `%` pada `%translate(...)` di dalam `case()`; ini hanya penanda ruang,
  bukan bagian yang ikut dicetak bersama kotak elektronik.
- `lid()`: tutup. Memotong bukaan LCD di tengah berdasarkan `lcd_w` dan `lcd_h`,
  dua lubang LED memakai `led_d`, satu lubang buzzer memakai `buzzer_d`, dan
  ventilasi tambahan di tutup memakai `vent_*`. Silinder memakai `$fn = 24`
  (LED, gland, DC, penyangga) dan `$fn = 32` (buzzer).

Di akhir berkas, `case()` dirender apa adanya, lalu `lid()` dirender di atasnya
dengan `translate([0, case_y + 12, 0])` supaya lubang terlihat saat pratinjau.

Parameter beserta nilai nominal yang benar-benar tertulis di `floodalert_case.scad`
(dan kolom nominal yang bersesuaian di `params.csv`):

- `wall = 2.4`, `case_x = 100`, `case_y = 70`, `case_z = 35`, `lid_t = 2.4`,
  `clearance = 0.35`.
- `box_x = 80`, `box_y = 50`, `box_z = 30`, `box_wall = 2.0` (wadah air).
- `lcd_w = 0`, `lcd_h = 27`, `lcd_depth = 12` (modul LCD 2004 20x4).
- `led_d = 5.5`, `buzzer_d = 12.2`, `gland_d = 8.0`, `usb_w = 12.5`,
  `usb_h = 6.5`, `dc_d = 6.5`.
- `stand_d = 7.0`, `stand_h = 8.0`, `stand_inset = 7.0`.
- `vent_w = 2.0`, `vent_l = 16.0`, `vent_count = 5`, `vent_gap = 5.0`.

`params.csv` memakai header `parameter,nilai_nominal,nilai_terukur,catatan`.
Kolom `nilai_terukur` kosong untuk semua 26 baris parameter: belum ada satupun
nilai hasil pengukuran fisik yang tercatat. Ini berarti semua ukuran masih menunggu
validasi terhadap komponen nyata, bukan sekadar LCD.

Placeholder yang paling eksplisit menunggu pengukuran nyata:

- `lcd_w = 0` ditandai TBD di `floodalert_case.scad`, kosong di kolom nominal dan
  terukur `params.csv`, serta TBD di tabel `README.md`.
- `lcd_h` dan `lcd_depth` punya nilai nominal (`27` dan `12`) di `.scad`, tetapi
  kolom `nilai_terukur`-nya kosong dan tabel LCD di `README.md` menandai dimensi
  LCD sebagai TBD. Jadi nilai tersebut tidak boleh dipakai sebagai hasil ukur.
- `README.md` melarang mengisi dimensi LCD dari dugaan; yang harus diukur adalah
  lebar dan tinggi PCB (bukan jendela tampilan), lebar dan tinggi jendela 20x4,
  posisi lubang mounting dari sudut PCB, kedalaman modul plus header I2C termasuk
  kabel, serta ruang kabel dan cable exit.

Keselarasan desain lain yang tercatat di `README.md`: orientasi cetak badan dengan
dasar menempel meja dan tutup dicetak terbalik; `clearance = 0.35 mm` sebagai titik
awal yang bisa dinaikkan 0,1-0,2 mm bila lubang terlalu ketat; dinding 2,4 mm dan
penyangga 7 mm hanya untuk prototyping, bukan beban struktural.

## Flow
Alur kerja dimensioning dan pembuatan enclosure:

1. Ukur komponen fisik dengan jangka sorong: ESP32 DevKit, LCD 2004 (20x4), LED,
   buzzer, kabel sensor, dan wadah air. Isi kolom `nilai_terukur` di `params.csv`.
2. Salin angka hasil ukur dari `params.csv` ke variabel di bagian atas
   `floodalert_case.scad`, mengganti nilai nominal/TBD.
3. Buka `floodalert_case.scad` dengan OpenSCAD; modul `case()` dan `lid()` dirender
   untuk pratinjau geometri (wadah air hanya penanda transparan).
4. Export ke STL dari OpenSCAD. Berkas `*.stl` tidak di-commit ke repositori.
5. Cetak 3D sesuai orientasi di `README.md`, lalu verifikasi pasang (fit) dengan
   komponen nyata; sesuaikan `clearance` bila perlu.

Gate sebelum mencetak (dari `README.md`): foto bagian belakang LCD dan pastikan
modul I2C dipakai; bila ternyata LCD paralel 16 pin, hentikan dan minta desain
ulang, jangan membuat variasi firmware kedua. Ukur tegangan SDA/SCL dan turunkan
pull-up 5 V ke 3,6 V atau kurang sebelum ke ESP32. Pastikan hanya satu sumber 5 V
teratur (jangan gabungkan keluaran konverter, jangan 5 V ke pin 3V3, jangan USB
bersamaan jalur 5 V/3V3). Periksa polaritas buzzer pada modul nyata (aktif HIGH
atau aktif LOW).

Semua ambang dan besaran V/I/R/P tetap harus berasal dari pengukuran nyata;
prosedurnya ada di `docs/calibration.md`.

Verifikasi yang tercantum di `README.md`: hitung modul dengan
`grep -c 'module case\|module lid' hardware/enclosure/floodalert_case.scad`
(harus 2), pastikan pencarian token komponen proyek lama kosong, dan pastikan
`git status --short` tidak menampilkan `*.stl`.

## Integration
Tool: OpenSCAD untuk membuka dan merender `.scad` serta mengekspor STL. Parsing
parameter mudah dibaca dari `params.csv` (CSV empat kolom) sebagai lembar kerja
pengukuran sebelum disalin ke variabel `.scad`.

Hubungan dengan hardware dan firmware (sesuai isi berkas):

- ESP32 DevKit: ditampung oleh badan `case()`; empat penyangga (`stand_d`,
  `stand_h`, `stand_inset`) menopang papan; bukaan USB (`usb_w`, `usb_h`) dan
  jack DC (`dc_d`) di sisi kanan memberi akses daya/konektor.
- Sensor ketinggian air: kabelnya masuk lewat lubang gland di sisi kiri (`gland_d`);
  wadah air transparan (`box_*`) ditandakan di luar kotak elektronik sebagai
  penanda ruang perakitan, bukan hasil cetak.
- LCD 2004 20x4 lewat I2C: bukaan di `lid()` mengikuti `lcd_w` dan `lcd_h`;
  kedalaman modul (`lcd_depth`) dipakai untuk perencanaan ruang, bukan geometri
  pemotongan di modul saat ini.
- LED merah dan hijau (`led_d`) serta buzzer (`buzzer_d`): lubangnya berada di
  `lid()`; dua lubang LED dan satu lubang buzzer.
- Ventilasi (`vent_*`) ada di dinding belakang `case()` maupun di `lid()`.

Cross-referensi dokumen: `README.md` merujuk `docs/calibration.md` untuk prosedur
pengukuran dan menegaskan file ini BELUM print-ready; kotak 100x70x35 mm tidak
dianggap cukup untuk LCD 2004 sebelum seluruh ukuran di tabel LCD diisi.
`AGENTS.md` menegaskan `*.stl` sengaja tidak disimpan dan ukuran nyata diisi di
`params.csv` lalu disalin ke `floodalert_case.scad`.
