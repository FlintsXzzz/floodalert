# Standar Kualitas FLOODALERT

Dokumen ini menentukan standar verifikasi, kondisi kelulusan, dan artefak bukti untuk setiap tahap kerja FLOODALERT. `AGENTS.md` merujuk ke sini; aturan tidak boleh diduplikasi tanpa peninjauan.

## Enam Perintah Verifikasi

### 1. Guard Proposal

- Perintah: blok `bash` di `.github/workflows/ci.yml` pada job `proposal-guard`, dijalankan lokal maupun lewat CI.
- Kondisi lulus: semua pemeriksaan lolos — BAB I–V, placeholder logo, placeholder `[Isi]`, RAB Rp193.000/Rp228.000, tanpa `†L`, tanpa CJK, baris maksimal 10000 karakter.
- Artefak bukti: output `Pemeriksaan proposal lulus`.

### 2. Compile Arduino CLI

- Perintah: `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`
- Kondisi lulus: kompilasi lolos tanpa error.
- Artefak bukti: log build dan perkiraan ukuran flash.
- Catatan: compile bukan bukti fisik.

### 3. Build PlatformIO

- Perintah: `pio run -d firmware/FLOODALERT -e <env>` untuk `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, dan `esp32dev-mqtt-ota`.
- Urutan: env dieja sequential satu per satu untuk menghindari race pada build directory (khususnya pada mount WSL).
- Kondisi lulus: semua env lolos; penggunaan flash ≤90%.
- Artefak bukti: build log per env.

### 4. Tes Native

- Perintah: `pio test -d tests/native -e native`
- Kondisi lulus: seluruh tes lolos.
- Artefak bukti: laporan Unity.

### 5. Tes Repo

- Perintah: `node --test tests/repo/*.test.js`
- Kondisi lulus: seluruh tes lolos.
- Artefak bukti: output `node --test`.

### 6. Hardware Gates

- Gate LCD: foto bagian belakang LCD; I²C (SDA GPIO21 / SCL GPIO22) diverifikasi sebelum merangkai; LCD paralel 16 pin adalah stop.
- Gate tegangan SDA/SCL: tegangan ≤3,6 V sebelum disambung ke GPIO ESP32.
- Gate sumber daya: satu sumber 5 V teratur; USB/5 V/3V3 bersifat eksklusif.
- Gate polaritas buzzer: aktif HIGH vs aktif LOW diverifikasi dari modul nyata.
- Gate kalibrasi ambang: nilai `SENSOR_ON`/`SENSOR_OFF` dari pengukuran nyata, dengan histeresi 10–20%.
- Kondisi lulus: semua gate lolos.
- Artefak bukti: catatan pengukuran dan hasil percobaan nyata.

## Catatan Penting

- Compile lolos bukan bukti fisik; bukti fisik ditutup oleh hardware gates di atas.
- Semua nilai V/I/R/P baru harus berasal dari pengukuran nyata, bukan perkiraan.
