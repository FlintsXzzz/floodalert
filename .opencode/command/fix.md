---
description: Perbaikan terarah cacat yang sudah diketahui sambil mempertahankan semua kontrak
---

Perbaiki cacat spesifik.

Aturan:
- Sentuh permukaan sekecil mungkin.
- Pindahkan logika ke `logic.h` bila murni.
- Perbarui tes kontrak terkait pada perubahan yang sama bila kontrak berubah; bukti perubahan kontrak eksplisit.
- Setelah perbaikan, seluruh verifikasi (`docs/QUALITY-BAR.md`, sequential, proposal-guard) harus tetap lulus.
- Jangan memperkenalkan fitur baru.
- Jangan menandai hardware gate selesai tanpa bukti pengukuran nyata.

Proses:
1. Reproduksi cacat dari deskripsi atau tes gagal.
2. Identifikasi akar penyebab (kutip `berkas:baris`).
3. Implementasi perbaikan minimal yang benar.
4. Jalankan verifikasi penuh.
5. Laporkan perilaku sebelum/sesudah.
