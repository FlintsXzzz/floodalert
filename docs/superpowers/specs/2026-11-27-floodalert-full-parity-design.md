# Desain: FLOODALERT setara SMARTLUX (penuh), tanpa prompt manual

Tanggal: 2026-11-27<br>
Status: menunggu persetujuan

## Maksud

User ingin proyek `floodalert` mencapai kualitas SMARTLUX **seluruhnya** — proposal, firmware, tes, enclosure, CI, dan dokumentasi — tanpa harus mengetik ulang instruksi panjang setiap kali. Repo saat ini hanya berisi proposal + hardening GitHub; `AGENTS.md` masih berbunyi "proposal saja, tanpa firmware".

## Tujuan

1. Menjadikan `AGENTS.md` satu sumber aturan kerja yang dibaca otomatis oleh agen apa pun yang masuk ke repo, sehingga urutan kerja tidak perlu diulang di prompt.
2. Mem-port seluruh kemampuan rekayasa SMARTLUX ke FLOODALERT dengan isi yang benar-benar FLOODALERT.
3. Menjamin tiap tahap punya bukti verifikasi yang bisa dijalankan ulang.

## Non-tujuan / anti-tujuan

- Tidak menyalin LDR, PIR, MOSFET, OLED, endpoint lama, atau angka `batasAir = 1500` sebagai nilai final.
- Tidak mengubah keputusan desain yang sudah disepakati: satu tingkat peringatan, histeresis `SENSOR_ON`/`SENSOR_OFF`, LCD wajib dengan pemeriksaan I²C vs paralel, satu sumber 5 V.
- Tidak mengisi placeholder `[Isi]` / `[TEMPAT LOGO RESMI SEKOLAH]`.
- Tidak mengklaim hasil pengukuran fisik yang belum dilakukan di prototipe nyata.

## Pendekatan yang dipilih

**Kontrak kualitas dulu, baru port.** Kombinasi dari dua opsi yang dibahas: tulis aturan+checklist di repo, lalu port semua artefak dengan aturan itu sebagai pengemudi. Alternatif "port langsung lalu rapikan" ditolak karena risiko kode SMARTLUX tertinggal; alternatif "fork SMARTLUX" sudah ditolak sebelumnya karena membawa histori, firmware lama, gambar base64, dan CI lama.

## Bentuk kontrak kualitas

- `AGENTS.md` ditulis ulang sebagai kontrak: apa repo ini, batasan yang mengikat, urutan kerja wajib, dan definisi "selesai" untuk tiap bagian. File ini dibaca otomatis, jadi tidak perlu prompt tambahan.
- `docs/QUALITY-BAR.md` berisi checklist verifikasi terperinci (perintah, angka minimum, artefak bukti). `AGENTS.md` merujuk ke sini; tidak ada aturan yang diduplikasi secara bertentangan.
- Satu pintu masuk manusia: `/build-floodalert` berupa instruksi singkat yang meminta agen mengikuti `AGENTS.md` + `docs/QUALITY-BAR.md` secara berurutan. Tidak ada skill baru di luar repo.

## Isi port (urutan kerja)

1. **Fondasi firmware** — `firmware/FLOODALERT/` berisi `.ino`, `logic.h` murni tanpa Arduino, `secrets.example.h`, `sketch.yaml`, `README.md`, `platformio.ini`. Pin: GPIO34 sensor, 26 LED merah, 27 LED hijau, 25 buzzer, 21/22 I²C LCD. Semua ambang dari kalibrasi, bukan konstanta tetap.
2. **Logika murni & tes native** — fungsi untuk keputusan basah/kering dengan histeresis, median 5 sampel ADC, validasi ambang, konversi tegangan/konduktivitas, dan estimasi daya. `tests/native/` (Unity, `platform = native`) menguji batas-batasnya. RED → GREEN → REFACTOR untuk fungsi yang baru.
3. **Fitur pendukung setara SMARTLUX** — dashboard HTTP, token akses dari `secrets.h`, OTA opsional dengan kata sandi sendiri, MQTT/HA discovery opt-in, `GET /api/status`, `/api/history`, `/api/export`, `/chart`, dan written persisten di NVS. LCD menggantikan OLED; tidak ada BH1750/PIR/MOSFET.
4. **Enclosure** — `hardware/enclosure/` berisi `.scad` parametrik (wadah air + kotak elektronik + lubang LCD/kabel), `params.csv`, dan `README.md` Indonesia. Tidak ada STL biner.
5. **CI & tes repo** — `ci.yml` diperluas: guard proposal yang ada + compile Arduino CLI + matrix PlatformIO + `pio test -d tests/native` + `node --test tests/repo`. `tests/repo/*.test.js` menjaga pin, endpoint, batas PROGMEM, dan tidak ada peninggalan SMARTLUX di firmware FLOODALERT.
6. **Dokumentasi** — perbarui `README.md`, `CHANGELOG.md`, `docs/calibration.md`, `.github/SECURITY.md`, dan proposal BAB II/III agar mengacu ke firmware dan tes yang baru. Angka hasil compile/test dicatat apa adanya.

## Keputusan yang saya tetapkan (bukan pertanyaan untuk user)

Hasil builder-check dibahas berikut; ini saya tetapkan agar implementasi tidak perlu bertanya lagi.

1. **LCD**: firmware hanya mendukung I²C. Bila foto bagian belakang menunjukkan LCD paralel 16 pin, itu adalah gate hardware — berhenti dan minta desain ulang, bukan membuat varian firmware kedua. Pull-up 5 V pada SDA/SCL (batas ≈3,6 V) masuk ke tabel pin, pemeriksaan sebelum daya, dan tes repo.
2. **Ambang**: konstanta contoh `SENSOR_ON`/`SENSOR_OFF` boleh ada di kode dan tes, tetapi diberi label jelas sebagai contoh, ditimpa oleh kalibrasi dan disimpan di NVS. Bukan nilai final; `batasAir = 1500` tidak dipakai.
3. **Kontrak parity**: `/api/status` memakai 22 kunci FLOODALERT (`sensor_raw`, `sensor_v`, `wet`, `alarm`, `led`, `buzzer`, `sensor_on`, `sensor_off`, `lcd`, `lcd_addr`, `uptime_s`, `e_wh`, `p_mw`, `mode`, `delay_s`, `boot_phase`, `i2c_devices`, `wifi_state`, `token_required`, `ota_enabled`, `mqtt_enabled`, `hist_len`). MQTT/HA memakai 9 entitas (`alarm`, `wet`, `sensor_raw`, `sensor_v`, `led_red`, `led_green`, `buzzer`, `power_mw`, `energy_wh`). NVS menyimpan `e_wh`, `sensor_on`, `sensor_off`, `delay_s`, `mode`. Empat env PlatformIO: `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, `esp32dev-mqtt-ota`. Anggaran PROGMEM: `INDEX_HTML` ≤ 8192 B, `CHART_HTML` ≤ 4096 B; batas flash 90%.
4. **Pintu masuk**: `/build-floodalert` ditempatkan di `.opencode/command/build-floodalert.md` dan disebut dari `AGENTS.md`. Isinya hanya instruksi: ikuti `AGENTS.md` lalu `docs/QUALITY-BAR.md` secara berurutan. Tidak ada skill di luar repo.
5. **Perbaikan sebelum firmware dibuat**: guard CI harus menerima placeholder logo dalam bentuk ter-escape (`\\[TEMPAT...\\]`) — pemeriksaan `grep -F '[TEMPAT...]'` saat ini gagal. `.gitignore` harus menambah `firmware/FLOODALERT/secrets.h`, `firmware/FLOODALERT/.pio/`, dan `firmware/FLOODALERT/build/` sebelum ada file firmware. Pemeriksaan "tanpa peninggalan SMARTLUX" diperluas ke seluruh repo, bukan hanya firmware.

## Sumber daya/energi — keputusan saya (sudah saya cek)

**Pilihan: INA219 high-side pada rel 5 V, alamat 0x40, berbagi bus I²C dengan LCD.** Alasannya:

- Aturan `AGENTS.md:21` mensyaratkan V/I/R/P berasal dari pengukuran. INA219 adalah pengukuran digital langsung; mengisi nilai dari multimeter secara manual tidak otomatis dan bukan parity SMARTLUX; menghitung dari tegangan nominal melanggar aturan.
- Firmware SMARTLUX sudah memakai pola ini (`setCalibration_32V_2A()`, shunt 0,1 Ω, ±3,2 A) dan helper `energyIncrementWh()`. Pola itu dapat dipakai ulang tanpa menyalin LDR/PIR/MOSFET.
- Data lapangan: modul CJMCU-219 di toko Indonesia Rp20.000–37.000, resolusi ≈0,8 mA pada konfigurasi 2 A (≈0,1 mA jika memakai mode 400 mA, tetapi puncak arus WiFi ESP32 dapat melebihi 400 mA, jadi 2 A lebih aman), akurasi ≈1%, alamat default 0x40 — tidak bentrok dengan LCD 0x27/0x3F.
- Konsekuensi yang harus ikut diubah saat implementasi: BOM/RAB proposal (tambah ≈Rp25.000 → elektronik Rp193.000, total Rp228.000), tabel pin dan diagram blok, tabel komponen, prosedur §3.7-F, K3 (satu sumber 5 V, USB dicabut saat pengukuran), dan Lampiran 3. Kalau INA219 tidak terpasang, firmware lanjut tanpa pengukuran dan mencatatnya di status — seperti perilaku SMARTLUX.

## Verifikasi ("selesai" berarti)

- `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` lolos.
- `pio run -d firmware/FLOODALERT` lolos untuk setiap env yang didefinisikan.
- `pio test -d tests/native -e native` lolos seluruh tes.
- `node --test tests/repo/*.test.js` lolos.
- Guard proposal lokal lolos (BAB I–V, placeholder, angka RAB, tanpa CJK/†L).
- `git status` hanya menunjukkan file yang memang disengaja diubah; `smartlux` tidak tersentuh.

## Yang diserahkan ke agen (keputusan kecil)

- Nama fungsi dan struktur file mengikuti pola SMARTLUX agar mudah diverifikasi, tetapi isinya ditulis ulang untuk sensor air.
- Fitur OTA/MQTT tetap opt-in seperti di SMARTLUX; tidak diaktifkan default.
- Angka PROGMEM/flash/RAM dicatat dari hasil compile nyata, bukan diperkirakan.

## Risiko

- Port besar rawan menyisakan nama atau perilaku SMARTLUX → dicegah tes repo dan grep peninggalan.
- Keterbatasan free-tier subagent → gunakan agen yang tersedia; jika gagal, lakukan edit langsung dan audit dengan `code-reviewer`.
- Hardware nyata belum ada → hasil compile/test bukan bukti alat bekerja; tetap dicatat sebagai gate fisik.
