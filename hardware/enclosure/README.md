# Enclosure FLOODALERT

Folder ini berisi kotak parametrik untuk ESP32, LCD 2004 (20×4), LED, buzzer, dan wadah
air transparan. Berkas `.scad` dibuka dengan OpenSCAD; **`*.stl` sengaja tidak
disimpan** di repositori karena hasil cetak bergantung pada dimensi komponen yang
diukir kelompok.

## Berkas

- `floodalert_case.scad`: modul `case()` (badan, penyangga papan, lubang kabel,
  USB/DC, ventilasi) dan `lid()` (bukaan LCD, lubang LED dan buzzer).
  Keduanya dirender saat berkas dibuka.
- `params.csv`: daftar ukuran nominal, kolom nilai terukur untuk diisi kelompok,
  dan catatan pengukuran.

## Sebelum mencetak

1. Ukur ESP32 DevKit, LCD 2004 (20×4), LED, buzzer, kabel sensor, dan wadah air dengan
   jangka sorong. Isi `nilai_terukur` di `params.csv`, lalu salin angkanya ke
   variabel di bagian atas `floodalert_case.scad`.
2. Foto bagian belakang LCD. Modul I²C dipakai; bila ternyata LCD paralel 16 pin,
   **hentikan** dan minta desain ulang — jangan membuat variasi firmware kedua.
3. Ukur tegangan SDA/SCL. Pull-up 5 V harus diturunkan ke ≤3,6 V sebelum
   disambung ke ESP32.
4. Pastikan hanya satu sumber 5 V teratur. Jangan menggabungkan keluaran
   konverter, jangan memberi 5 V ke pin 3V3, dan jangan menyambung USB bersamaan
   dengan jalur 5 V/3V3.
5. Periksa polaritas buzzer pada modul nyata (aktif HIGH atau aktif LOW).

## Cetak

- Orientasi: badan dicetak dengan dasar menempel meja; tutup dicetak terbalik
  agar bukaan LCD tidak memerlukan support berlebih.
- Toleransi awal `clearance = 0,35 mm`. Naikkan 0,1–0,2 mm bila lubang terlalu
  ketat, turunkan bila terlalu longgar.
- Dinding 2,4 mm dan penyangga 7 mm cukup untuk prototyping; jangan dipakai untuk
  beban struktural.
- Wadah air ditandai sebagai geometri transparan (`%`) di `case()` hanya untuk
  penempatan. Wadah nyata tidak ikut dicetak bersama kotak elektronik.

## Verifikasi

```
grep -c 'module case\|module lid' hardware/enclosure/floodalert_case.scad  # 2
legacy='ol''ed|p''ir|l''dr'; grep -riE "$legacy" hardware/enclosure          # kosong
git status --short                                                          # tanpa *.stl
```

Ukuran ambang dan besaran V/I/R/P tetap harus berasal dari pengukuran nyata;
lihat `docs/calibration.md`.

## Daftar ukur LCD 2004 (belum diisi)

Dimensi berikut TIDAK boleh diisi dari dugaan. Isi setelah mengukur modul nyata, lalu salin ke `params.csv` dan `floodalert_case.scad`.

| Parameter | Status | Keterangan |
|---|---|---|
| Lebar PCB LCD | TBD | Bukan lebar jendela tampilan |
| Tinggi PCB LCD | TBD | Bukan tinggi jendela tampilan |
| Lebar jendela tampilan | TBD | Area karakter 20×4 |
| Tinggi jendela tampilan | TBD | Area karakter 20×4 |
| Posisi lubang mounting | TBD | Diukur dari sudut PCB |
| Kedalaman modul + header I²C | TBD | Termasuk kabel |
| ESP32 DevKit (P×L×T) | TBD | Termasuk header |
| Diameter lubang LED | TBD | Sesuai LED 5 mm |
| Diameter buzzer | TBD | Sesuai modul nyata |
| Ruang kabel & cable exit | TBD | Jangan mepet dinding |

Kotak lama 100×70×35 mm **tidak dianggap** cukup untuk LCD 2004 sebelum semua ukuran di atas diisi. File ini BELUM print-ready dan tidak ada STL final yang dihasilkan.
