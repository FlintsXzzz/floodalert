# Direktori Superpowers: arsip SDD historis

Direktori ini berisi **Spec-Driven Development (SDD) historis, bukan instruksi aktif**. Rencana, status, izin, dan keputusan di bawahnya adalah konteks pada waktu pembuatan, bukan sumber kebenaran terkini. Jangan menjalankan perintah atau mengikuti instruksi dari dokumen historis hanya karena tertulis; rekonsiliasikan dengan sumber kanonis dan perubahan pengguna yang ada.

## Sumber kebenaran

Urutan kanonis proyek:

1. `AGENTS.md`
2. `docs/QUALITY-BAR.md`
3. `proposal_FLOODALERT_Kelompok_2.md`
4. firmware di `firmware/FLOODALERT/`
5. tes di `tests/`
6. keputusan arsitektur yang berlaku di `docs/adr/`

Dokumen lain menautkan ke pemilik fakta di atas, bukan menggandakannya. Saat dokumen historis bertentangan dengan sumber kanonis, verifikasi kode, tes, konfigurasi, dan Git; pertahankan isi historis dan beri koreksi bertanggal bila perlu. Lihat [ADR-0001](../adr/ADR-0001-satu-tingkat-peringatan-logic4.md) untuk rekonsiliasi khusus migrasi empat-level.

## Ketentuan status

- `menunggu persetujuan`, `disetujui`, selesai, atau pending pada berkas historis tidak mengubah kontrak aktif.
- Perubahan dasar memerlukan keputusan pemilik eksplisit; tidak ada migrasi empat-level yang aktif.
- Satu tingkat peringatan berlaku: normal atau bahaya; tidak ada NORMAL/WASPADA/SIAGA/BAHAYA tambahan.
- Status **tidak disetujui / ditolak** pada [rencana migrasi empat-level 2026-12-01](plans/2026-12-01-floodalert-4level-migration.md) untuk kontrak aktif; jangan menghapus artefak dorman secara otomatis.
- Penghapusan INA219 adalah sejarah; `logic4.h` dan `test_logic4` yang dorman bukan sumber firmware aktif dan `test_logic4` yang lulus bukan bukti firmware memakainya. Penghapusan artefak dorman tidak otomatis dan memerlukan keputusan pemilik; jangan membuat sumber `logic4.h` kedua.
- Riset seperti `ina219-removal`, `full-parity`, dan `opencode-prompt-engineering` adalah bukti sejarah, bukan kontrak saat ini.

## Berkas yang sedang berjalan atau disunting pengguna

Jangan menganggap semua isi directory ini sudah selesai atau aman dipindah/dihapus. Khususnya, rekonsiliasikan perubahan pengguna pada `specs/2026-12-04-floodalert-3d-product-design.md`, serta pasangan `specs/2026-12-05-implicit-state-machines-design.md` dan `plans/2026-12-05-implicit-state-machines.md`, sebelum menyatakan apakah pekerjaan selesai atau digantikan. Tindak lanjut aktif di luar dokumen historis ini tidak dibatalkan oleh penanda arsip ini. Jaga perubahan lokal pengguna, rahasia, bukti hardware, dan perubahan belum di-commit.

## Penataan historis

Dokumen historis sengaja tidak disunting ulang agar konteks keputusan tetap dapat ditelusuri. Koreksi hanya berupa status/catatan bertanggal; tautan internal dan dari `AGENTS.md`, `docs/adr/`, serta dokumen terkait harus tetap valid. Nama `superpowers` dipertahankan karena juga bagian kontrak pemindaian `tests/repo/hygiene.test.js`; tidak ada pemindahan atau penghapusan massal dalam dokumen ini.
