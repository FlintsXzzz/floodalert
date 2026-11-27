# Kebijakan Keamanan

## Versi yang didukung

| Versi | Didukung |
| --- | --- |
| `main` (terbaru) | Ya |
| Rilis lama | Tidak |

## Melaporkan kerentanan

Jangan membuka Issue publik untuk masalah keamanan. Gunakan pelaporan
kerentanan privat GitHub:

[Laporkan kerentanan](https://github.com/FlintsXzzz/floodalert/security/advisories/new)

Sertakan langkah reproduksi, dampak, dan berkas yang terpengaruh. Kami berusaha
membalas dalam 48 jam dan menutup masalah yang terkonfirmasi dalam 14 hari.

## Catatan keamanan proyek ini

FLOODALERT adalah repositori dokumentasi, bukan perangkat IoT dan bukan layanan
jaringan. Tidak ada firmware, dashboard, API, atau kredensial di sini.

- Jangan commit kata sandi, token, kunci API, atau data pribadi siswa ke
  repositori. Pertahankan placeholder `[Isi]` untuk NIS dan data hasil
  pengujian sampai diisi secara sengaja oleh kelompok.
- `Juknis.pdf` dan `Pembagian.pdf` ikut disalin dari repositori SMARTLUX yang
  sudah publik. Periksa kembali isi `Pembagian.pdf` bila data anggota tidak
  ingin dipublikasikan; berkas dapat dihapus dari repositori ini.
- Workflow CI hanya membaca berkas dan menjalankan pemeriksaan teks; tidak
  mengunggah artefak, tidak memakai secrets, dan tidak memiliki izin tulis
  selain `contents: read`.
- Dependabot hanya memantau versi GitHub Actions. Tidak ada manifest paket
  bahasa di repositori ini, sehingga tidak ada pembaruan dependensi otomatis
  untuk perangkat lunak lain.
- Jika kemudian firmware ditambahkan, jangan gunakan ulang token turunan MAC
  SMARTLUX sebagai kata sandi: ancaman dan model kepercayaannya berbeda.
