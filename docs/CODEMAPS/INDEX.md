# Codemap FLOODALERT — Indeks Navigasi

**Terakhir diperbarui:** 2026-12-06
**Basis:** isi working tree repositori pada tanggal di atas (124 berkas terlacak
git, ditambah berkas working-tree yang ditandai khusus di
[FILES.md](FILES.md))
**Bahasa:** Indonesia, mengikuti aturan dokumen di `AGENTS.md`

Folder ini adalah lapisan navigasi di atas codemap per folder yang sudah ada.
Folder ini **tidak menggantikan** codemap tersebut; bila ada perbedaan, ikuti
sumber kebenaran di bawah, lalu perbarui kedua tempat.

## Peta di folder ini

| Berkas | Isi | Mulai dari sini bila… |
|---|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | Gambaran sistem, diagram komponen, alur data, batas kepercayaan, matriks build | ingin memahami bagaimana bagian-bagian saling terhubung |
| [MODULES.md](MODULES.md) | Modul per modul: tujuan, lokasi, berkas kunci, dependensi, ekspor publik, contoh pakai | ingin memanggil memakai suatu fungsi/API atau mencari pemilik suatu perilaku |
| [FILES.md](FILES.md) | Peta direktori dan berkas: struktur pohon, peran tiap berkas kunci | ingin tahu berkas apa yang ada di suatu folder |

## Codemap per folder (detail yang sudah ada)

| Peta | Cakupan |
|---|---|
| [codemap.md](../../codemap.md) | Atlas akar repositori: tanggung jawab, desain, alur, integrasi |
| [firmware/codemap.md](../../firmware/codemap.md) | Lapisan firmware: dua jalur build, pemisahan logika murni vs glue |
| [firmware/FLOODALERT/codemap.md](../../firmware/FLOODALERT/codemap.md) | Inti firmware: tabel mesin status murni per mesin, rute HTTP, NVS, WiFi/OTA/MQTT |
| [hardware/codemap.md](../../hardware/codemap.md) | Lapisan perangkat keras fisik dan pinout yang harus cocok dengan firmware |
| [hardware/enclosure/codemap.md](../../hardware/enclosure/codemap.md) | Enclosure OpenSCAD: parameter, modul `case()`/`lid()`, gate sebelum cetak |

Tidak ada `dashboard/codemap.md`; peta struktur dashboard ada di
[`dashboard/README.md`](../../dashboard/README.md) (dan diringkas di
[MODULES.md](MODULES.md) bagian Dashboard).

## Urutan baca yang disarankan

1. [`AGENTS.md`](../../AGENTS.md) — batasan desain yang mengikat dan jebakan
   yang mudah terlewat. Selalu mulai dari sini.
2. [`codemap.md`](../../codemap.md) — atlas satu halaman seluruh repo.
3. [ARCHITECTURE.md](ARCHITECTURE.md) — lalu turun ke peta folder yang relevan.
4. [`docs/QUALITY-BAR.md`](../QUALITY-BAR.md) — enam perintah verifikasi yang
   menjadi definisi selesai; jangan mengarang perintah lain.

## Hierarki sumber kebenaran

| Urutan | Sumber | Menentukan |
|---|---|---|
| 1 | `proposal_FLOODALERT_Kelompok_2.md` | Dokumen proposal ujian praktik |
| 2 | `firmware/FLOODALERT/` | Perilaku perangkat |
| 3 | `tests/repo/*.test.js` dan `tests/native/` | Kontrak yang ditegakkan tes |
| 4 | `docs/QUALITY-BAR.md` | Definisi selesai dan hardware gate |
| 5 | `AGENTS.md` | Instruksi kerja agen + batasan desain |

Codemap (termasuk folder ini) adalah peta, bukan sumber kebenaran. Bila peta
dan kode tidak cocok, kode yang benar.

## Kapan memperbarui folder ini

Perbarui ketiga peta (dan codemap per folder terkait) ketika:

- modul atau direktori baru ditambahkan atau dihapus;
- ekspor publik, rute HTTP, kunci NVS, atau kunci `/api/status` berubah;
- build flag/define kompilasi baru bermakna perilaku (`FLOODALERT_*`);
- dependensi eksternal baru masuk (`platformio.ini`, `sketch.yaml`,
  `dashboard/package.json`).

Perubahan kosmetik tanpa perubahan API/struktur tidak wajib memperbarui peta.

## Pemeliharaan

- Tanggal "Terakhir diperbarui" di tiap peta harus diperbarui pada edit
  berikutnya.
- Jalankan loop cepat setelah mengubah dokumen:
  `node --test tests/repo/*.test.js` (tes repo juga memindai berkas teks;
  rincian token yang ditolak ada di `tests/repo/hygiene.test.js`, jangan
  disalin ke dokumen).
- Compile lolos bukan bukti fisik; bukti fisik hanya lewat hardware gate di
  [`docs/QUALITY-BAR.md`](../QUALITY-BAR.md).
