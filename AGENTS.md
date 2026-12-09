# AGENTS.md — FLOODALERT

## Apa repositori ini

Proposal Ujian Praktik Fisika Kelompok 2 (SMAN Cahaya Madani Banten Boarding School, 2026/2027) untuk alat peraga peringatan ketinggian air: sensor konduktivitas di GPIO34, ESP32 DevKit, LCD 2004 (20×4) I²C, LED merah/hijau, dan buzzer. Repositori sudah pada keselarasan penuh 0.2.0 — proposal, firmware, tes, CI, enclosure, dan dokumentasi — jadi tidak ada tahap yang "akan lahir" lagi; perubahan berikutnya memperbaiki yang sudah ada.

Sumber kebenaran: `proposal_FLOODALERT_Kelompok_2.md` (dokumen), `firmware/FLOODALERT/` (perilaku), `tests/repo/*.test.js` (kontrak yang ditegakkan), `docs/QUALITY-BAR.md` (definisi selesai).

Riset prior art dan daftar ide adopsi (sudah dinilai terhadap batasan desain di bawah): `docs/research/2026-11-29-prior-art-open-source.md` (open-source) dan `docs/research/2026-11-29-proprietary-prior-art.md` (produk properti). Visualisasi alur, pratinjau monitor, dan kode grafik: `docs/visualisasi.md` serta `docs/monitor-preview.html`.

## Perintah verifikasi

Enam perintah di `docs/QUALITY-BAR.md` adalah definisi selesai; jangan mengarang perintah lain. Verifikasi dulu, baru klaim selesai; hardware gate hanya lulus dengan bukti pengukuran nyata.

```
arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT
pio run -d firmware/FLOODALERT -e esp32dev        # lalu -mqtt, -ota, -mqtt-ota
pio test -d tests/native -e native
node --test tests/repo/*.test.js
```

- Guard proposal tidak punya skrip terpisah: jalankan blok `bash` job `proposal-guard` di `.github/workflows/ci.yml` (isinya sama dengan `tests/repo/proposal.test.js`).
- Env PlatformIO **wajib sequential**, satu per satu: build directory di mount WSL saling menimpa bila dijalankan paralel.
- Loop cepat saat mengedit dokumen/tes: `node --test tests/repo/*.test.js` (±0,3 s). Tes ini juga menjaga isi `AGENTS.md` dan `QUALITY-BAR.md`, jadi edit keduanya lalu jalankan ulang.
- Compile lolos bukan bukti fisik; bukti fisik hanya lewat hardware gate di `docs/QUALITY-BAR.md`.

## Jebakan yang mudah terlewat

- `tests/repo/hygiene.test.js` memindai hampir semua berkas teks (kecuali `.github`, `.pio`, `CHANGELOG.md`, `tests/repo`) dan menolak nama komponen proyek pendahulu serta `batasAir = 1500` tanpa penanda "bukan nilai final". Jangan menyebut nama proyek lama itu di dokumen mana pun — daftar token ada di tes, bukan di sini.
- `tests/repo/firmware.test.js` mengunci: `/api/status` tepat 20 kunci mode default (termasuk `sensor_fault`; gabungan tekstual 35 kunci dengan 15 kunci mode 4-level), peta pin, kunci NVS (`sensor_on`, `sensor_off`, `delay_s`, `mode`), `loop()` tanpa `delay()`, `ACTION_GATE_MS = 300UL`, dan dua literal `R"slx(...)"` dengan batas 8192 B (`INDEX_HTML`, harus literal pertama) dan 4096 B (`CHART_HTML`). Menambah field status atau HTML berarti memperbarui tes.
- Baris `function` di dalam HTML/JS sengaja diindentasi **satu spasi** agar `ino2cpp` PlatformIO tidak membacanya sebagai prototipe C++.
- `logic.h` harus bebas Arduino: `tests/native` mengompilasinya di host lewat `-I../../firmware/FLOODALERT`, dan `FLOODALERT.ino` memakai header yang sama.
- `platformio.ini` harus tetap tepat empat env, broker `192.0.2.10` (TEST-NET-1) muncul dua kali, dan CI menjaga `p > 90.0` di keempat build. `mqtt.h` harus tetap utuh di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.
- Arduino CLI dan PlatformIO memakai paket LCD berbeda (`LiquidCrystal I2C` 1.1.2 vs `LiquidCrystal_I2C` 1.1.4) dan instalasi library terpisah. Jangan menyamakan versi tanpa menguji kedua jalur.
- `firmware/FLOODALERT/.pio/` sudah ada di working tree dan di-gitignore; jangan commit artefak build atau `secrets.h`.
- Angka RAB `Rp168.000`/`Rp203.000` dan placeholder proposal dikunci tes — jangan "merapikan" keduanya.
- `/api/config` dan `/api/override` hanya POST; Origin yang dikirim harus cocok persis scheme + authority (`faOriginAllowed`), ditolak `Origin ditolak`; GET tidak boleh memutasi.
- Pindai hygiene hanya mencakup ekstensi tertentu (`.md`, `.ino`, `.h`, `.ini`, `.js`, `.yml`, `.csv`, `.scad`, `.txt`, `.example`, plus `CODEOWNERS`); berkas `.ts`/`.tsx`/`.py`/`.json` **tidak** terpindai — kode dashboard dan CadQuery tidak ikut terjaga tes itu, tetapi `.md` di kedua pohon tetap wajib bersih token.
- Edit Python CadQuery dengan penggantian teks persis (mis. skrip kecil), lalu cek `git diff --stat`: editor di sesi ini pernah memformat ulang seluruh `cad/*.py` (ratusan baris) dari edit satu baris — revert churn format, commit hanya baris yang dimaksud. Mengimpor modul-modul itu menulis `__pycache__/` (sudah di-gitignore).
- `.slim/` adalah state lokal sesi/codemap dan sudah di-gitignore; jangan commit isinya.

## Batasan desain yang mengikat

- Mode default satu tingkat peringatan saja: normal atau bahaya. Mode 4-level opsional (`FLOODALERT_MODE_4LEVEL`, ADR-0002) menambah label NORMAL/WASPADA/SIAGA/SIAGA TINGGI/BAHAYA dari empat elektroda digital; tidak ada level WARNING/DANGER tambahan di luar itu.
- Histeresis `SENSOR_ON`/`SENSOR_OFF` dengan selisih 10–20% dari `SENSOR_ON`. Nilai contoh di firmware (`SENSOR_ON_EXAMPLE`) bukan nilai final; ambang berasal dari kalibrasi dan disimpan di NVS.
- ESP32 DevKit: GPIO34 = sensor air (ADC1, input-only, ≤3,3 V), GPIO26 = LED merah via 220 Ω, GPIO27 = LED hijau via 220 Ω, GPIO25 = buzzer, GPIO21/22 = LCD I²C (0x27/0x3F). Mode 4-level: pin L1–L4 dari profil di `pin_profile.h` — default GPIO32/33/34/35 (strobo L3/GPIO34), atau `FLOODALERT_PINS_MINIKIT` GPIO25/18/27/32 (strobo L4/GPIO32); GPIO25/26/27 tidak di-drive ESP32 (LED level + buzzer milik rangkaian transistor papan).
- Papan MiniKit MH-ET LIVE V2.0: micro-USB; pin `VCC` = 5 V; `SVP`/`SVN` = GPIO36/39 input-only; JTAG GPIO12–15; pin flash `SD0`–`SD3`/`CLK`/`CMD` dilarang untuk sinyal; hindari strapping GPIO0/2/5/12/15.
- LED merah dan buzzer aktif hanya saat air melewati ambang; LED hijau saat normal. LCD menampilkan `STATUS: AMAN` / `AIR TINGGI!`.
- LCD wajib. Verifikasi jenisnya dari foto bagian belakang LCD sebelum merangkai; LCD paralel 16 pin adalah gate stop — hentikan dan minta desain ulang, jangan membuat varian firmware kedua.
- Tampilan LCD memakai state machine murni `FaLcdState` di `logic.h` (`faLcdChooseState`), bukan urutan `delay()`. Urutan startup: power on → logo ASCII → initialization (bilah progres 4 tonggak nyata) → hardware check → system ready; bila sensor gagal validasi, layar fault menggantikan ready. Prioritas tetap: alarm air > sensor rusak > monitor > info > splash/boot. Jangan menambah level peringatan di luar ADR-0002 atau membuat LCD memengaruhi keputusan alarm. Durasi dapat dipersingkat dengan `-DFLOODALERT_BOOT_FAST` atau dilewati dengan `-DFLOODALERT_BOOT_SKIP`. Rincian di `docs/lcd-ascii-ui.md`; setiap baris wajib tepat 20 karakter ASCII.
- Tegangan SDA/SCL harus ≤3,6 V (batas GPIO ≈3,6 V) sebelum disambung ke ESP32: adapter 3,3 V, lepas pull-up 5 V, atau penggeser level.
- Gunakan satu sumber 5 V teratur; jangan paralelkan keluaran konverter, jangan masukkan 5 V ke 3V3, dan jangan memakai lebih dari satu jalur daya USB/5 V/3V3 bersamaan.
- Setiap nilai ambang dan besaran V/I/R/P harus berasal dari pengukuran nyata; prosedurnya di `docs/calibration.md`.

## Firmware: opsi kompilasi dan rahasia

- `firmware/FLOODALERT/secrets.h` di-gitignore; salin dari `secrets.example.h`. Tanpa berkas itu firmware tetap build dan jatuh ke AP `FLOODALERT-XXXX` (nama SSID memakai 4 hex MAC terakhir; sandi AP **tidak turunan MAC**, tidak konstanta publik, tidak dibuat di repositori; opsional `FLOODALERT_AP_PASS` bila `faValidApPass` 8..63 ASCII printable tidak satu karakter berulang; bila absent/lemah sandi **acak per perangkat 128-bit/32 hex** disimpan NVS kunci `ap_pass`, persisten; sandi AP dicetak HANYA ke Serial lokal untuk provisioning di `startAccessPoint()`; trusted LAN, tidak TLS).
- `FLOODALERT_ENABLE_MQTT` + `FLOODALERT_BROKER`: MQTT + discovery Home Assistant (7 entitas). Tanpa define, kode MQTT tidak dikompilasi.
- `FLOODALERT_OTA_PASS` minimal 12 karakter, memuat >=3 dari 4 kelas (huruf kecil, huruf besar, angka, simbol), tidak satu karakter berulang, listen di `floodalert.local:8266`; tidak boleh sama dengan `FLOODALERT_TOKEN`.
- `FLOODALERT_SENSOR_INVERT` membalik logika sensor.
- `FLOODALERT_MODE_4LEVEL`: mode 4-level digital (`logic4.h`, ADR-0002), diteruskan per-build (bukan env kelima); default mati. `FLOODALERT_PINS_MINIKIT` memilih profil pin MiniKit dan hanya valid bersama flag ini. ESP32 hanya membaca level; LED level dan buzzer milik hardware papan. Polaritas/titik sadap masih `// VERIFIKASI:` sampai pengukuran `docs/calibration.md` §7.
- Env `esp32dev-ota` dan `esp32dev-mqtt-ota` hanya untuk CI dan memakai sandi contoh publik — jangan pernah di-flash ke perangkat nyata.
- Perangkat untuk trusted LAN: token bukan pengganti TLS.

## Dashboard web dan CadQuery (di luar enam perintah)

- `dashboard/` adalah aplikasi React/Vite/TypeScript terpisah dengan demo sebagai default. Mode live-nya hanya bekerja melawan firmware yang dibangun dengan `FLOODALERT_MODE_4LEVEL`: kunci `water_level` dan `sensors.level_1..4` di `/api/status` berada di balik define itu, jadi build default satu-tingkat membuat `parseStatus` menolak respons (`ContractError` → state error di UI). Jangan "memperbaiki" parser agar menerima bentuk ADC lama tanpa keputusan kontrak di `dashboard/docs/API-CONTRACT.md`.
- Saat menyentuh `dashboard/`, jalankan skrip di `dashboard/package.json` (`typecheck`, `test`, `build`) dari folder itu — CI tidak menjalankannya dan keenam perintah di atas tidak mencakupnya. Repo dashboard tanpa lockfile: install dengan `npm install --no-package-lock` supaya tidak lahir `package-lock.json` tak terignore; `node_modules/` dan `dist/` sudah di-gitignore.
- Peta struktur `dashboard/` ada di `dashboard/README.md` (barisnya di `codemap.md`); tidak ada `dashboard/codemap.md`.
- CadQuery (`hardware/enclosure/cadquery/cad/`): perubahan dimensi hanya lewat `cad/params.py`; angka bertanda `[PH]` adalah estimasi foto, ukur bagian nyata sebelum produksi; hasil export (STEP/STL/GLB/SVG) tidak disimpan — dibuat ulang dari `cad/`. Runtime-nya butuh `cadquery`+OCP yang tidak ada di CI; bila tidak terpasang, verifikasi berhenti di syntax check dan laporkan NOT RUN, jangan klaim PASS.

## Aturan dokumen

- Tulis dalam bahasa Indonesia; pertahankan format heading dan tabel proposal.
- Placeholder `[Isi]` dan `[TEMPAT LOGO RESMI SEKOLAH]` sengaja kosong dan dijaga tes — jangan diisi otomatis.
- `hardware/enclosure/`: `*.stl` sengaja tidak disimpan; ukuran nyata diisi di `params.csv` lalu disalin ke `floodalert_case.scad`. Pengecualian teks: `hardware/enclosure/cadquery/` adalah sumber CadQuery Rev B suplemen (tanpa biner hasil export) — bukan pengganti jalur OpenSCAD di atas; lihat `cadquery/README-IMPORT.md`.
- Pintu masuk kerja: `/build-floodalert`, yang mengikuti `AGENTS.md` lalu `docs/QUALITY-BAR.md`.

## Repository Map

A full codemap is available at `codemap.md` in the project root.

Before working on any task, read `codemap.md` to understand:
- Project architecture and entry points
- Directory responsibilities and design patterns
- Data flow and integration points between modules

For deep work on a specific folder, also read that folder's `codemap.md`.
