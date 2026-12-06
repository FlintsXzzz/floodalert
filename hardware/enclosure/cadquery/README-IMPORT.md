# Catatan impor CadQuery Rev B

Sumber: `floodalert-3d-revB.zip` (md5 `ba7e4872f1b0109faae90efebf0bb164`),
diimpor 2026-12-05 sebagai teks sumber saja: `cad/*.py`, `docs/*.md`, dan
`README.md` upstream. Zip Rev A tidak diimpor (sudah tergantikan Rev B).

Tidak diimpor (semua dihasilkan ulang dari `cad/` — lihat README upstream
bagian Rebuild): `exports/step/` (~26 MB), `exports/stl/` (~9 MB),
`exports/glb/` (~39 MB), `renders/*.png`, `drawings/` (SVG/PNG/PDF),
pipeline `render/` beserta `package-lock.json`-nya, dan
`docs/validation_results.json`.

## Hubungan dengan konvensi enclosure repo

Repo ini memakai OpenSCAD: ukuran nyata di `params.csv` lalu disalin ke
`floodalert_case.scad`, dan `*.stl` sengaja tidak disimpan. Pohon CadQuery
ini adalah **sumber alternatif/suplemen** untuk tata letak Rev B
(152 × 114 × 68 mm, LCD kiri, kolom LED vertikal L1 bawah → L4 atas, buzzer
di bawahnya) — bukan pengganti `params.csv`/`floodalert_case.scad` dan bukan
kasing yang sama. Pacu perubahan dimensi hanya lewat `cad/params.py` bila
bekerja di pohon ini, dan jangan menyalin angka antar-sumber tanpa mengukur
bagian nyatanya.

Dimensi bertanda **[PH]** di `cad/params.py` adalah estimasi foto: ukur papan
indikator dan sensor PCB nyata sebelum produksi (daftar pengukurannya ada di
`docs/REFERENCE-ANALYSIS.md`). Sesuai catatan upstream: enclosure ini hanya
tahan cipratan menurut desain — **bukan IP-rated, belum diuji kemasukan air,
dan belum disertifikasi keselamatan listrik**.
