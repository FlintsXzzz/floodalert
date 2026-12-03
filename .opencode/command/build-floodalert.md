---
description: Alur kerja FLOODALERT — baca kendala, rencanakan minimal, implementasi, verifikasi
---

Jalankan alur kerja resmi FLOODALERT dengan `AGENTS.md` dan `docs/QUALITY-BAR.md` sebagai sumber kebenaran tunggal.

### Urutan Baca Wajib
1. Baca `AGENTS.md` seluruhnya.
2. Baca `docs/QUALITY-BAR.md` seluruhnya.
3. Baca bagian terkait `docs/lcd-ascii-ui.md` atau `docs/calibration.md` bila perubahan menyentuh LCD atau kalibrasi.

### Protokol Eksekusi
1. Nyatakan ulang permintaan pengguna dalam satu kalimat.
2. Cantumkan setiap aturan mutlak dan kontrak tes di `AGENTS.md` yang bisa terdampak perubahan ini.
3. Usulkan diff minimal (logika murni diutamakan di `logic.h`); jangan menyentuh firmware, tes, atau dokumen di luar kebutuhan.
4. Implementasi.
5. Jalankan verifikasi lengkap. Jangan mengarang perintah; gunakan tepat enam perintah di `docs/QUALITY-BAR.md`, PlatformIO wajib sequential satu per satu, ditambah proposal-guard:

```bash
# proposal-guard: jalankan blok bash job proposal-guard di .github/workflows/ci.yml
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT
pio run -d firmware/FLOODALERT -e esp32dev
pio run -d firmware/FLOODALERT -e esp32dev-mqtt
pio run -d firmware/FLOODALERT -e esp32dev-ota
pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota
pio test -d tests/native -e native
node --test tests/repo/*.test.js
```

6. Bila tes gagal, perbaiki sebelum menyatakan selesai.
7. Jangan menandai hardware gate selesai; hanya lewat bukti pengukuran nyata di `docs/QUALITY-BAR.md`.

### Format Keluaran
- Ringkasan perubahan
- Berkas yang disentuh
- Hasil verifikasi (lulus/gagal + persen flash)
- Risiko tersisa atau hardware gate yang masih PENDING
