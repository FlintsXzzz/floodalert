# Audit Follow-up FLOODALERT — 2026-11-29

## Ringkasan eksekutif

Audit lanjutan dilakukan pada repositori FLOODALERT yang sudah berada pada keselarasan 0.2.0. Tujuan utama: mengoreksi spesifikasi LCD aktual (LCD 2004 — 20 kolom × 4 baris, I²C) di seluruh firmware, tes, dokumentasi, proposal, dan enclosure, serta menutup celah keamanan web dan keandalan startup yang ditemukan. Semua perubahan perangkat lunak bersifat reversibel dan terverifikasi oleh enam perintah verifikasi yang sudah ditetapkan. Tidak ada perubahan yang menjanjikan hasil fisik: semua hardware gate tetap **PENDING/BLOCKED** sampai ada bukti pengukuran nyata. Tidak ada commit/push yang dilakukan.

## Baseline repositori

- Commit awal: `c49ec61` (`fix: harden sensor fault handling and document FLOODALERT visuals`)
- Cabang: `main`
- Remote: `https://github.com/FlintsXzzz/floodalert.git`
- Status working tree awal: bersih (tanpa perubahan belum tersimpan)
- Versi alat: Node v24.21.0, arduino-cli 1.6.0, PlatformIO 6.2.0
- Sumber kebenaran: `AGENTS.md`, `docs/QUALITY-BAR.md`, `tests/repo/*.test.js`, `firmware/FLOODALERT/`, proposal

## Tinjauan arsitektur

Arsitektur tidak diubah secara struktural: firmware tetap satu sketch `.ino` dengan `logic.h` murni (tanpa Arduino) untuk logika dan helper yang dapat diuji di host, `mqtt.h` opsional di balik `FLOODALERT_ENABLE_MQTT`, WebServer pada port 80 dengan tujuh rute, ADC median 5 sampel dengan subsampling 5 ms berbasis `millis()`, NVS dengan dirty-check, serta dashboard mandiri dalam `INDEX_HTML`/`CHART_HTML` (PROGMEM). Kontrak 23 kunci `/api/status` dipertahankan persis.

Perubahan yang dilakukan menambah helper murni (`faOriginAllowed`, `faPadRow`, dan pembantu parser origin) ke `logic.h` dan memakainya dari sketch; tidak ada lapisan baru, dependency baru, atau perubahan pin.

## Tinjauan perangkat keras

Foto bagian belakang LCD menunjukkan modul **2004 (20×4)** dengan backpack I²C, bukan 16×2. Firmware kini memakai `LCD_COLUMNS = 20`, `LCD_ROWS = 4`, konstruktor `LiquidCrystal_I2C(lcdAddr, 20, 4)`, empat baris tampilan, dan buffer `char line[21]` yang di-pad penuh oleh `faPadRow` agar tidak ada karakter sisa. SDA/SCL tetap GPIO21/GPIO22.

Pemindaian bus I²C kini mencetak setiap alamat terdeteksi ke Serial dan tidak menganggap keberadaan perangkat I²C sebagai keberhasilan inisialisasi LCD. Inisialisasi LCD hanya ditandai berhasil setelah konstruktor, `init()`, dan `backlight()` berjalan pada alamat yang ada.

Dimensi fisik enclosure **tidak diukur**. Nilai `lcd_w`/`lcd_h` dikosongkan dan ditandai TBD; CAD diberi catatan eksplisit **bukan final/print-ready**. Ukuran 100×70×35 mm tidak dianggap pasti cukup. Harga LCD 20×4 belum diverifikasi; angka RAB lama dipertahankan sebagai estimasi historis karena total RAB dikunci tes.

## Tinjauan firmware

Temuan dan perbaikan:

1. **Startup LED (P1).** `greenOn` awalnya `true` dan `digitalWrite(PIN_LED_GREEN, HIGH)` di `setup()`, sehingga menyalakan indikator AMAN sebelum sensor divalidasi. Kini `greenOn = false` dan pin depan hijau di-`LOW`; hijau hanya aktif setelah `faGreenAllowed(...)` memberi izin pada sampel valid.
2. **LCD 16×2 → 20×4 (P1).** Lihat tinjauan perangkat keras. `refreshLcd()` memakai empat baris: identitas, status, ADC/tegangan, dan INA219 (atau `INA: TIDAK ADA`).
3. **Headers HTTP (P0).** Tidak ada `server.collectHeaders()`, sehingga `server.header("Cookie"/"Origin"/"Host")` tidak pernah terisi dan seluruh otorisasi gagal. Kini `collectHeaders({"Cookie","Origin","Host"}, 3)` dipanggil sebelum `server.begin()`.
4. **Origin (P1).** Pemeriksaan lama `origin.endsWith(host)` menerima suffix berbahaya. Diganti `faOriginAllowed()` yang membandingkan skema http/https, host persis (case-insensitive), dan port tervalidasi (80/443 implisit), menolak userinfo, path, query, fragmen, dan port bukan standar.
5. **Metode state-changing (P1).** `/api/config` dan `/api/override` kini menolak selain POST dengan 405; dashboard memakai `fetch(..., {method:'POST', body:'mode=...'})`.
6. **INA219 tidak tersedia (P2).** `p_mw` kini `-1` ketika INA tidak terdeteksi; dashboard menampilkan `N/A`, membedakan "tidak ada pengukuran" dari "daya nol nyata". Alias MQTT `power_mw` mengikuti sentinel yang sama.
7. **Scan I²C (P2).** Alamat terdeteksi dicetak ke Serial; pesan eksplisit bila tidak ada perangkat.

Yang dipertahankan karena sudah benar: diagnostik sensor fault (`sensor_fault`, `SENSOR?`), tidak ada `delay()` di `loop()`, median 5 sampel + subsampling 5 ms, validasi NVS 10–20% dan 5–200 s dengan dirty-check, 23 kunci status, CSP ketat, payload MQTT tanpa duplikasi kunci, OTA opt-in, dan batas PROGMEM.

## Tinjauan keamanan

- Autorisasi memakai cookie `floodalert_auth` dengan `HttpOnly`, `SameSite=Strict`, `Path=/`; token tidak pernah dikirim melalui query URL (enrollment POST ke `/`).
- Token fallback diturunkan dari MAC dan dicetak di Serial; dokumentasi menyatakan keterbatasannya — ini **bukan** kriptografi kuat dan perangkat ditujukan untuk trusted LAN.
- `faOriginAllowed()` diuji di host dengan 11 assertion positif/negatif.
- Rate limiting `ACTION_GATE_MS = 300UL` dengan HTTP 429 dipertahankan; tepat dua lokasi `!authorized() || !actionAllowed()` tetap ada.
- MQTT tetap plain, tanpa username/password/TLS, dan didokumentasikan sebagai fitur trusted-LAN-only. OTA tetap opt-in; kredensial contoh CI tidak pernah untuk perangkat nyata.

## Tinjauan cakupan tes

- `node --test tests/repo/*.test.js`: 24/24 lolos (dua kali, sebelum dan sesudah edit dokumen).
- `pio test -d tests/native -e native`: 16/16 lolos — 14 tes lama ditambah `test_fa_origin_allowed` dan `test_fa_pad_row`.
- Tes native baru menguji parser origin (suffix evil, subdomain, userinfo, path, ftp, host kosong, port non-default, malformed) dan padding 20 karakter (panjang pas, pemotongan, buffer 21, penolakan buffer terlalu kecil).

## Tinjauan dokumentasi

Seluruh spesifikasi aktif kini menyebut LCD 2004 (20×4): `AGENTS.md`, `README.md`, `docs/QUALITY-BAR.md`, `docs/calibration.md`, `docs/visualisasi.md`, `docs/monitor-preview.html`, `platformio.ini`, enclosure, proposal, dan `SECURITY.md`. `CHANGELOG.md` menyimpan catatan historis 16×2 (diizinkan sebagai sejarah) dengan entri `[Unreleased] - 2026-11-29` yang menjelaskan perubahan. Satu-satunya kemunculan "16×2" lain adalah judul sitasi eksternal di proposal dan dokumen superpowers bersejarah; keduanya bukan spesifikasi aktif. Template `[Isi]`/`[TEMPAT LOGO RESMI SEKOLAH]` dan angka RAB tetap utuh.

## Daftar isu prioritas

| ID | Severity | File | Evidence | Root cause | Dampak | Perbaikan | Acceptance |
|----|----------|------|----------|------------|--------|-----------|------------|
| F-01 | P0 | `FLOODALERT.ino` | Tidak ada `collectHeaders()`; `server.header("Cookie")` selalu kosong | Header WebServer tidak dikumpulkan otomatis | Semua akses terautorisasi ditolak | `collectHeaders` sebelum `server.begin()` | Repo test + build lolos; perilaku runtime diverifikasi di hardware (PENDING) |
| F-02 | P1 | `FLOODALERT.ino`, `logic.h` | `origin.endsWith(host)` | Perbandingan suffix | CSRF via domain suffix | `faOriginAllowed()` + tes host | 11 assertion lolos |
| F-03 | P1 | `FLOODALERT.ino`, `INDEX_HTML` | `/api/override?mode=` via GET | State change pada GET | Perubahan status tanpa POST/CSRF | POST + 405 + JS update | Repo test lolos |
| F-04 | P1 | `FLOODALERT.ino` | `greenOn=true`, `digitalWrite(GREEN,HIGH)` | Indikator AMAN sebelum validasi | False-safe | LOW saat startup, izin via `faGreenAllowed` | Tes `green_allowed` lolos |
| F-05 | P1 | firmware + docs + enclosure | Konstruktor `(addr,16,2)`, 2 baris | LCD aktual 2004 | Tampilan terpotong | 20×4, `char line[21]`, `faPadRow` | Build + repo tests + doc search lolos |
| F-06 | P2 | `FLOODALERT.ino` | `scanI2C()` hanya menghitung | Tidak ada log alamat | Sulit verifikasi alamat fisik | Print alamat ke Serial | Build lolos; alamat nyata PENDING |
| F-07 | P2 | `FLOODALERT.ino`, dashboard | `p_mw=0` saat INA absen | Tidak ada sentinel | Daya nol ≠ tidak ada data | `-1` + `N/A` | Repo test + build lolos |
| F-08 | P2 | enclosure | `lcd_w=72`, `lcd_h=27` dari 16×2 | Dimensi diandaikan | CAD salah untuk 2004 | Field TBD + checklist ukur | Tidak print-ready; gate PENDING |

## Perbandingan sebelum/sesudah

| Aspek | Sebelum | Sesudah |
|-------|---------|---------|
| LCD | 16×2, 2 baris, `char line[17]` | 2004 20×4, 4 baris, `char line[21]` + `faPadRow` |
| Header HTTP | Tidak dikumpulkan | Cookie/Origin/Host dikumpulkan sebelum `server.begin()` |
| Origin | `endsWith(host)` | `faOriginAllowed()` (skema + host + port) |
| Metode tulis | GET/POST diterima | POST saja (405 untuk lain) |
| LED hijau startup | HIGH / `greenOn=true` | LOW / `greenOn=false` |
| INA219 absen | `p_mw = 0` | `p_mw = -1`, dashboard `N/A` |
| Scan I²C | Hitung saja | Cetak alamat ke Serial |
| Enclosure | 72×27 mm (16×2) | TBD, belum diukur, bukan print-ready |
| Tes native | 14 | 16 |
| Flash (Arduino CLI) | 1.009.692 B (77%) | 1.031.844 B (78%) |
| RAM global | 61.400 B (18%) | 61.540 B (18%) |

## Hasil verifikasi

| Perintah | Hasil |
|----------|-------|
| `node --test tests/repo/*.test.js` | 24/24 lolos (0 gagal) |
| `pio test -d tests/native -e native` | 16/16 lolos |
| `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` | EXIT 0 — flash 1.031.844 B (78%), RAM 61.540 B (18%) |
| `pio run -e esp32dev` | Lolos, flash 78,4% |
| `pio run -e esp32dev-mqtt` | Lolos, flash 78,7% |
| `pio run -e esp32dev-ota` | Lolos, flash 78,9% |
| `pio run -e esp32dev-mqtt-ota` | Lolos, flash 79,2% |
| Proposal guard (blok `proposal-guard` di CI) | `Pemeriksaan proposal lulus` |

Semua env PlatformIO dijalankan **sekuensial**. Seluruh penggunaan flash di bawah batas 90%.

## Hardware gates

| Gate | Status | Keterangan |
|------|--------|------------|
| LCD 2004 (20×4) I²C teridentifikasi & initialized | PENDING | Firmware siap; perlu foto belakang + inisialisasi nyata |
| Tegangan SDA/SCL ≤3,6 V | PENDING | Perlu pengukuran dengan multimeter sebelum merangkai |
| Alamat LCD hasil scan nyata | PENDING | Firmware mencetak alamat; belum dijalankan di perangkat |
| Satu sumber 5 V teratur | PENDING | Perlu verifikasi fisik |
| INA219 (modul, shunt, wiring, kalibrasi) | PENDING | `setCalibration_32V_2A()` perlu dicocokkan dengan shunt nyata |
| Buzzer (polaritas & arus) | PENDING | Perlu verifikasi modul/datasheet |
| Kalibrasi sensor (nilai nyata) | PENDING | Ambang dari pengukuran basah/kering, bukan angka contoh |
| Histeresis 10–20% dari SENSOR_ON | PENDING | Perlu nilai ON/OFF terukur |
| Perilaku alarm (uji air berulang) | PENDING | Perlu uji fisik berulang |
| Enclosure (dimensi vs komponen) | BLOCKED | Dimensi LCD 2004 belum tersedia; CAD belum print-ready |

Kompilasi tidak mengubah satu pun gate di atas menjadi PASS.

## Risiko tersisa

- Otorisasi dan validasi origin baru hanya dibuktikan oleh tes statis/host; perlu uji runtime pada perangkat dan jaringan nyata.
- Token fallback berbasis MAC bukan kriptografi kuat; perangkat hanya untuk trusted LAN.
- Dimensi enclosure dan harga LCD 20×4 tidak diverifikasi; jangan dipakai untuk cetak final atau klaim biaya.
- Kalibrasi sensor, shunt INA219, polaritas buzzer, dan tegangan I²C memerlukan alat ukur dan komponen fisik.

## Ringkasan rekayasa akhir

```
PROJECT: FLOODALERT

BASELINE:
- Starting commit: c49ec61
- Branch: main
- Initial working-tree state: bersih (tanpa perubahan belum tersimpan)

IMPLEMENTED:
- Migrasi LCD 16x2 -> LCD 2004 (20x4): konstanta 20/4, konstruktor (addr,20,4),
  empat baris, buffer char line[21], padding penuh via faPadRow (tanpa karakter sisa).
- Scan I2C mencetak alamat terdeteksi ke Serial; tidak ada klaim sukses tanpa init nyata.
- p_mw = -1 bila INA219 tidak ada; dashboard menampilkan N/A (memisahkan
  "tidak ada pengukuran" dari "daya nol").
- Dokumentasi, proposal, enclosure, dan tes diselaraskan ke LCD 2004; workspace
  enclosure ditandai TBD/bukan print-ready.
- Dua helper murni baru di logic.h (faOriginAllowed, faPadRow) + 2 tes native.

SECURITY:
- server.collectHeaders({"Cookie","Origin","Host"}, 3) sebelum server.begin().
- Origin validation exact (skema http/https, host case-insensitive, port 80/443)
  menggantikan endsWith(host).
- /api/config dan /api/override sekarang POST-only (405 untuk metode lain);
  dashboard JS memakai POST.
- Cookie floodalert_auth: HttpOnly, SameSite=Strict, Path=/; token tidak di URL.
- ACTION_GATE_MS = 300UL dan 429 dipertahankan; keterbatasan token MAC didokumentasikan.
- MQTT plain tanpa auth/TLS didokumentasikan sebagai trusted-LAN-only; OTA opt-in.

HARDWARE MIGRATION:
- LCD 2004 (20x4) I2C, SDA GPIO21 / SCL GPIO22, alamat scan 0x27/0x3F.
- Enclosure: field lcd_w/lcd_h dikosongkan (TBD); checklist pengukuran ditambahkan;
  CAD bukan final/print-ready sampai dimensi fisik tersedia.

TEST RESULTS:
- Arduino CLI: EXIT 0, flash 1,031,844 B (78%), RAM 61,540 B (18%)
- PlatformIO: 4 env sekuensial lolos (78.4% / 78.7% / 78.9% / 79.2% flash)
- Native: 16/16 lolos
- Repository: 24/24 lolos (dua kali, sebelum dan sesudah edit dokumen)
- Proposal guard: Pemeriksaan proposal lulus

HARDWARE GATES:
- PASS: (tidak ada — tanpa bukti fisik)
- FAIL: (tidak ada)
- PENDING: LCD 2004, SDA/SCL <=3.6 V, alamat I2C nyata, sumber 5 V, INA219,
  buzzer, kalibrasi sensor, histeresis 10-20%, perilaku alarm
- BLOCKED: enclosure (dimensi LCD 2004 belum tersedia)

REMAINING RISKS:
- Validasi keamanan baru belum diuji runtime di perangkat/jaringan nyata.
- Token MAC-derived bukan kriptografi kuat; trusted LAN saja.
- Dimensi dan harga LCD 20x4 belum diverifikasi.
- kalibrasi/shunt/polaritas/tegangan I2C butuh pengukuran fisik.

MODIFIED FILES:
- firmware/FLOODALERT/FLOODALERT.ino
- firmware/FLOODALERT/logic.h
- tests/native/test/test_logic/test_logic.cpp
- firmware/FLOODALERT/platformio.ini
- AGENTS.md, README.md, CHANGELOG.md
- docs/QUALITY-BAR.md, docs/calibration.md, docs/visualisasi.md,
  docs/monitor-preview.html, docs/audit-2026-11-29-followup.md
- proposal_FLOODALERT_Kelompok_2.md
- hardware/enclosure/README.md, hardware/enclosure/params.csv,
  hardware/enclosure/floodalert_case.scad
- .github/SECURITY.md

GIT STATUS:
- Tidak ada commit/push. Perubahan di atas tersisa sebagai working-tree modifications.

FINAL ASSESSMENT:
- READY FOR HARDWARE VALIDATION
```

## Audit regresi pasca-pemutakhiran (2026-11-29)

### Perubahan terverifikasi

Pemeriksaan `git diff` independen mengonfirmasi: `collectHeaders` untuk Cookie/Origin/Host sebelum `server.begin()`; `faOriginAllowed` + `originAllowed()` pada ketiga rute berbasis Origin; `HTTP_POST` wajib untuk `/api/config` dan `/api/override`; LED hijau `LOW` saat awal; LCD 2004 20×4 dengan `faPadRow`; penanda `p_mw = -1` bila INA219 absen.

### Defek baru yang ditemukan dan diperbaiki

- Riwayat dan CSV mencatat daya 0 yang terukur padahal INA219 tidak ada. Diperbaiki dengan `hist[histHead].mw = inaOk ? milliWatt : -1.0f;` dan cabang CSV `NA`.
- Grafik menampilkan 0 untuk daya tidak tersedia. Diperbaiki dengan guard `N/A` pada baris tabel dan teks daya.
- Semua perbaikan dibuktikan dengan tes statis baru; tidak dijalankan pada perangkat fisik.

### Tes regresi baru

`tests/repo/regression.test.js` berisi 18 asersi sumber statis (bukan integrasi HTTP penuh): pendaftaran header, validasi Origin, POST-only, JS POST, helper murni, geometri LCD, empat baris + padding, LED awal, sentinel INA, grafik/CSV, kontrak 23 kunci, dan uniknya alias MQTT. Perilaku helper murni diuji di `tests/native` (16 kasus).

### Status pengujian

- `node --test tests/repo/*.test.js`: 42 lulus / 0 gagal.
- `pio test -d tests/native -e native`: 16/16 lulus.
- Enam perintah verifikasi dijalankan ulang setelah perubahan kode terakhir; hasilnya dicatat dalam laporan akhir.

### Gate hardware

Tidak ada gate yang berubah menjadi PASS. LCD, I2C ≤3,6 V, alamat LCD, suplai 5 V, INA219, buzzer, kalibrasi, histeresis, dan perilaku alarm tetap **PENDING/BLOCKED** tanpa bukti fisik.

### Penilaian akhir (terpisah)

- **SOFTWARE VERIFIED** — ya, seluruh tes dan build lolos.
- **READY FOR HARDWARE VALIDATION** — ya.
- **HARDWARE VALIDATED** — tidak.
- **READY FOR PHYSICAL DEMONSTRATION** — tidak.
