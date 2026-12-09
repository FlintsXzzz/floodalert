# Standar Kualitas FLOODALERT

Dokumen ini menentukan standar verifikasi, kondisi kelulusan, dan artefak bukti untuk setiap tahap kerja FLOODALERT. `AGENTS.md` merujuk ke sini; aturan tidak boleh diduplikasi tanpa peninjauan.

## Enam Perintah Verifikasi

### 1. Guard Proposal

- Perintah: blok `bash` di `.github/workflows/ci.yml` pada job `proposal-guard`, dijalankan lokal maupun lewat CI.
- Kondisi lulus: semua pemeriksaan lolos — BAB I–V, placeholder logo, placeholder `[Isi]`, RAB Rp168.000/Rp203.000, tanpa `†L`, tanpa CJK, baris maksimal 10000 karakter.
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

- Gate LCD: foto bagian belakang LCD 2004 (20×4); I²C (SDA GPIO21 / SCL GPIO22) diverifikasi sebelum merangkai; LCD paralel 16 pin adalah stop.
- Gate tegangan SDA/SCL: tegangan ≤3,6 V sebelum disambung ke GPIO ESP32.
- Gate sumber daya: satu sumber 5 V teratur; USB/5 V/3V3 bersifat eksklusif.
- Gate polaritas buzzer: aktif HIGH vs aktif LOW diverifikasi dari modul nyata.
- Gate kalibrasi ambang: nilai `SENSOR_ON`/`SENSOR_OFF` dari pengukuran nyata, dengan histeresi 10–20%.
- Gate wiring mode 4-level: kontinuitas L1–L4/COM ke pin profil (`pin_profile.h`: default GPIO32/33/34/35, MiniKit GPIO25/18/27/32), tegangan titik sadap ≤3,3 V di GPIO (atau pembagi tegangan), polaritas per input — prosedur `docs/calibration.md` §7.
- Kondisi lulus: semua gate lolos.
- Artefak bukti: catatan pengukuran dan hasil percobaan nyata.

## Catatan Penting

- Compile lolos bukan bukti fisik; bukti fisik ditutup oleh hardware gates di atas.
- Semua nilai V/I/R/P baru harus berasal dari pengukuran nyata, bukan perkiraan.

### Pembaruan 2026-11-30 (penghapusan INA219)

- INA219 (0x40) dan telemetri daya/energi dihapus dari firmware, riwayat, ekspor CSV, dashboard, dan discovery MQTT; pengukuran V/I/P kini hanya lewat multimeter sesuai `docs/calibration.md`.
- `/api/status` memancarkan 20 kunci; discovery Home Assistant memakai 7 entitas. Mode 4-level (ADR-0002) menambah 15 kunci dashboard pada builder yang sama (gabungan 35 kunci); discovery tetap 7 entitas.
- `GET /api/history` memakai bentuk `{"t":<detik>,"raw":<adc>,"v":<volt>,"wet":<bool>}` dan `GET /api/export` memakai header CSV `t,raw,v,wet`.

### Pembaruan 2026-11-30 (antarmuka LCD ASCII dan boot experience)

- LCD 20×4 menampilkan sembilan state (`FaLcdState`): power on, logo ASCII, initialization, hardware check, inisialisasi sensor, ready, monitor, alarm, dan sensor rusak. Rincian di `docs/lcd-ascii-ui.md`.
- Lima layar startup: power on ~1000 ms, logo ASCII ~1000 ms (total jendela splash 2000 ms), initialization ~1000 ms dengan bilah progres dari empat tonggak nyata, hardware check ~1100 ms, dan ready ~600 ms. Spinner 150 ms/frame (target 120–250 ms). `loop()` tidak memakai `delay()` dan hanya menulis baris yang berubah lewat cache.
- `FLOODALERT_BOOT_FAST` mempersingkat animasi 8× dan `FLOODALERT_BOOT_SKIP` melewatinya; keduanya tidak menonaktifkan validasi sensor maupun alarm.
- Delapan varian seni ASCII 20×4 tersedia lewat `faLcdArtRow()`; semua frame diuji panjangnya dan rentang byte ASCII-nya.
- Hardware check menampilkan hasil nyata: `ESP32 : OK` hanya bila kode berjalan, `LCD 2004 : OK/NO` dari `lcdOk`, dan `SENSOR : CHECK` sampai validasi selesai. Siap (`STATUS: STANDBY`) hanya setelah sensor divalidasi.
- Alarm air mendahului splash/boot; sensor rusak tidak pernah ditampilkan sebagai alarm air; `refreshLcd()` tidak memanggil keputusan alarm atau `digitalWrite()`.
- Tes native 33 kasus (26 lapisan murni + 7 keputusan 4-tingkat dorman di `test_logic4`, tidak dikompilasi ke firmware), tes repo 84 kasus. Ini bukti statis/runtime host, bukan bukti modul LCD fisik; gate LCD tetap PENDING.

### Pembaruan 2026-11-29 (LCD 2004)

- Firmware memakai `LCD_COLUMNS = 20`, `LCD_ROWS = 4`, dan buffer `char line[21]`; empat baris ditulis ulang setiap detik dengan padding penuh agar karakter lama tidak tersisa.
- Alamat LCD dipindai otomatis pada 0x27/0x3F; hasil pemindaian dicetak ke Serial Monitor.
- `server.collectHeaders` dipanggil sebelum `server.begin()` dengan array nama header agar otorisasi berfungsi: `const char *collectHeaders[] = {"Cookie", "Origin", "Host"}; server.collectHeaders(collectHeaders, 3);`.
- Validasi Origin memakai helper `faOriginAllowed()` (skema http/https, host persis, port normal) — bukan lagi `endsWith(host)`.
- Penulisan konfigurasi/override hanya via POST; dashboard memakai POST.
- LED hijau START LOW dan hanya menyala setelah sensor dinyatakan valid; tidak ada indikasi AMAN sebelum validasi.
- Enam perintah verifikasi di atas tetap menjadi definisi selesai. Status hardware gate TIDAK berubah karena kompilasi bukan bukti fisik.

### Pembaruan 2026-12-05 (verifikasi audit M-05/M-06/M-10/M-12/M-13/M-14)

- Verifikasi ulang terhadap tree: M-05, M-10, M-12c, dan M-13 terpenuhi; M-06 dan M-14 terpenuhi sebagian (sisa M-06: lock bentuk sumber `originAllowed`/`authorized`/`faPadRow`/`R"slx` di suite repo; sisa M-12a/M-12b/M-14 ditutup perubahan ini — lihat berikut).
- Hitungan tes pada catatan 2026-11-30 di atas sudah basi: per 2026-12-05, 40 kasus native (27 `test_logic` + 13 `test_logic4`) dan 93 kasus repo setelah tambahan tes penjaga. Angka pada tabel `README.md` kini dijaga tes `tests/repo/regression.test.js` yang menghitung `RUN_TEST(` dan `test(` secara langsung (M-12a/M-12b); mengubah jumlah tes mengharuskan tabel itu diperbarui.
- Pemindaian `tests/repo/hygiene.test.js` kini mencakup `.github/CODEOWNERS` di samping berkas tanpa ekstensi lain yang diizinkan (M-14); isi `.github` selain CODEOWNERS tetap di luar pindai sebagai riwayat.

### Pembaruan 2026-12-05 (mode 4-level, ADR-0002)

- Mode default tetap satu tingkat (20 kunci). Mode 4-level hanya via flag build `FLOODALERT_MODE_4LEVEL` (per-build, bukan env kelima): `PLATFORMIO_BUILD_FLAGS=-DFLOODALERT_MODE_4LEVEL pio run -d firmware/FLOODALERT -e esp32dev` dan padanan arduino-cli `--build-property "compiler.cpp.extra_flags=-DFLOODALERT_MODE_4LEVEL"`. Kedua mode wajib lulus build.
- Pada mode 4-level ESP32 hanya membaca pin level profil (`pin_profile.h`: default GPIO32–35, MiniKit GPIO25/18/27/32); LED level dan buzzer milik hardware papan indikator dan tidak di-drive firmware. Deteksi celah (kering di bawah basah) ditandai sebagai fault, bukan dibulatkan diam-diam; sesuai prioritas AGENTS, layar alarm air tetap menang atas layar fault sehingga teks fault tampil di baris keempat layar alarm.
- Hardware gate mode 4-level PENDING sampai pengukuran `docs/calibration.md` §7 dicatat (kontinuitas, tegangan kolektor kering/basah ≤3,3 V di GPIO atau pembagi tegangan, polaritas per input, SDA/SCL ≤3,6 V). Kompilasi lolos bukan bukti gate ini.

### Pembaruan 2026-12-07 (enrolmen body-only dan lane CI 4-level)

- Enrolmen token hanya menerima badan POST `text/plain`: query `?plain=<token>` ditolak karena `WebServer` menggabungkan argumen query ke tabel yang sama dengan argumen badan. Predikat murni `faEnrollBodyOnly` diuji native; `collectHeaders` kini mendaftarkan empat header (`Cookie`, `Origin`, `Host`, `Content-Length`).
- CI membangun mode 4-level di kedua toolchain (PlatformIO `esp32dev` + arduino-cli) dengan plafon flash 90%, sesuai "Kedua mode wajib lulus build".
- Skala peringatan 4-level 0..3 dipetakan eksplisit dari skala air 0..4 (`faWaterLevelToWarning`): alarm aktif sejak SIAGA TINGGI (L3), bukan hanya BAHAYA (L4). Label LCD/dashboard tetap memakai skala air 5-level (`faWaterLevelLabel`); tidak ada level WARNING/DANGER tambahan.
- `water_level` memakai histeresis yang sama dengan status peringatan. Pada mode 4-level, `delay_s` dan mode SILENT tidak berfungsi (hanya informatif) karena buzzer/LED dimiliki papan indikator; `sensor_raw`, `sensor_v`, `sensor_on`, `sensor_off` bukan pengukuran aktif di mode ini, dan `timestamp` berisi detik uptime (belum ada RTC/NTP).
- Fault celah dikonfirmasi setelah pola bertahan `LEVEL_FAULT_HOLD_MS` (jendela pulsa + debounce), dan pembersihannya butuh tiga sampel konsisten; transien surut air tidak dilaporkan sebagai fault.
