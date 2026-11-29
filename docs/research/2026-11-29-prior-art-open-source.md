# Riset prior art open-source untuk FLOODALERT — 2026-11-29

Tujuan: mencari proyek open-source sejenis untuk mengambil mekanisme yang sudah
terbukti, tanpa mengubah batasan desain yang mengikat di `AGENTS.md`. Semua URL
di bawah berasal dari pencarian GitHub dan dokumentasi resmi. Baris yang ditandai
"sumber kode sudah diperiksa" dibaca langsung; sisanya adalah inventarisasi dan
harus dibaca ulang sebelum dijadikan dasar implementasi.

## Verifikasi ulang dengan Exa dan Firecrawl (2026-11-29)

Bagian ini menambah bukti baru dari Exa (pencarian) dan Firecrawl (scrape).
Pencarian Firecrawl dengan pembatas `site:github.com` mengembalikan hasil kosong,
jadi penemuan berikut berasal dari Exa; berkas README yang disebut "terverifikasi"
benar-benar diambil dan dibaca.

| Proyek | Sumber | Fakta yang relevan |
| --- | --- | --- |
| BoatReporterESP | README resmi https://github.com/Robert336/BoatReporterESP — https://raw.githubusercontent.com/Robert336/BoatReporterESP/main/README.md (MIT, v1.1.8) | ESP32-WROOM dengan FreeRTOS + Arduino, PlatformIO, ADC 16-bit eksternal lewat I²C. Inti 1 menjalankan loop/sensor/status/WiFi/MQTT/web; inti 0 menjalankan notifikasi dan pemeriksa OTA. Watchdog tugas 10 s me-restart saat macet. Median 10 sampel, gerbang 1 Hz. Deteksi kabel macet (180 sampel identik), penolakan di luar rentang, dan notifikasi pemilik saat gagal terus-menerus. Kalibrasi dua titik disimpan di NVS. OTA dari GitHub Releases tiap 24 jam dengan pemeriksaan sinyal, pembatalan saat unduhan macet, dan rollback otomatis saat boot gagal. Unity: **61 tes host** (17 logika sensor, 44 mesin status) lewat `pio test -e native`, header murni + mock, serta build simulasi. 39 endpoint REST, portal captive, telemetri retained 13 field tiap 60 s. |
| smart-drain-flood-warning-system | https://github.com/vivekmpatne/smart-drain-flood-warning-system (MIT) | Dua ESP32 (sensor dan aktuator), sensor ultrasonik ditambah sakelar apung sebagai cadangan, MQTT EMQX, Node-RED, dashboard FlowFuse, cuaca OpenWeatherMap, dan email. Perataan EMA 30% sampel baru / 70% sampel lama, laju kenaikan air, dan topik status simpul. Penulis sendiri menyatakan ini uji coba ember, bukan pemasangan lapangan. |
| Mircho/tanksensor | https://github.com/Mircho/tanksensor | Rantai pengolahan tiga tahap: sampel tiap 50 ms → median jendela 5 → rata-rata 200 sampel (10 s) → EMA α=0,1 (≈95 s). Laporan lewat MQTT, webhook, WebSocket, dan endpoint HTTP `/status` serta `/raw`. Ada jalur cadangan bila layanan rumah tangga tidak terjangkau. Catatan: README pada cabang `main` tidak ditemukan, jadi rincian ini baru pada tingkat hasil pencarian. |
| watertank-monitor | https://github.com/jcamm3/watertank-monitor | Sensor jarak UART kedap air, buzzer dengan mode malam, antarmuka web dengan alat kalibrasi, Home Assistant lewat API terenkripsi, dan OTA. |
| ByteWaterlevel | https://github.com/Gamer08YT/ByteWaterlevel | Halaman status/konfigurasi/info, Basic Auth, relai, MQTT, mode AP dan klien, serta OTA. |
| tank-buddy | https://github.com/tank-buddy/tank-buddy (MIT) | MicroPython, Home Assistant lewat MQTT, antarmuka web yang dipasang dari peramban, dan sensor jarak ToF. |

### apa yang berubah dari rekomendasi sebelumnya

1. **Pola tes kita terbukti bisa jauh lebih luas.** BoatReporterESP memakai
   header murni + mock dan `pio test -e native` seperti `tests/native` kita,
   tetapi dengan 61 tes. Ini menguatkan P0 poin 1: tambahkan tes Unity untuk
   predikat validitas, bukan struktur tes baru.
2. **Deteksi kabel macet dan nilai di luar rentang kini punya preseden.**
   BoatReporterESP memakai 180 sampel identik dan penolakan di luar rentang;
   untuk FLOODALERT cukup ambil versi kecil: nol/dekat batas atas ditandai
   `SENSOR?` sebelum `faWetDecision`. Buzzer tetap dikunci pada bahaya.
3. **Rantai filter Mircho menjelaskan mengapa 5 sampel bertumpuk lemah:**
   median 5 ditambah jendela waktu dan EMA. Kita tidak boleh memakai `delay()`
   di `loop()`, jadi sub-sampel dijadwalkan dengan `millis()` seperti P0 poin 3.
4. **Laju kenaikan dan sensor cadangan ditolak untuk demo satu tingkat.**
   Ide dari `smart-drain` menambah kompleksitas dan sensor; status simpul MQTT
   sudah terwakili oleh LWT yang kita miliki.
5. **Kalibrasi dua titik di NVS sudah sesuai BoatReporterESP.** Tidak perlu
   menambah field; cukup pastikan `docs/calibration.md` menjelaskan arti
   `sensor_on` dan `sensor_off`.
6. **Watchdog dan rollback OTA tetap P1.** BoatReporterESP membuktikan pola itu
   mungkin, tetapi anggaran flash kita ≈78% dan perubahan partisi menyentuh CI
   serta keempat env PlatformIO.

Yang tetap ditolak: empat tingkat risiko `smart-drain`, tiga ambang pada tutorial
`projectech.in`, ADC eksternal dan sensor 4–20 mA, ketergantungan Node-RED atau
awan, serta probe basah 12/24 V atau 24 VAC.

## Ringkasan

1. **Mayoritas proyek sejenis memakai sensor ultrasonik atau kapasitif**, bukan
   konduktivitas seperti FLOODALERT. Jadi yang layak ditiru bukan metode
   penginderaannya, melainkan pola firmware, antarmuka, dan keandalan.
2. **FLOODALERT sudah lebih unggul** dari kebanyakan proyek itu dalam discovery
   Home Assistant: `availability_topic`, `expire_after`, blok `origin`, dan LWT
   dipasang sebelum CONNECT. Jangan meniru pola yang lebih sederhana.
3. Tiga celah nyata yang ditemukan dari audit kode kita sendiri:
   - Sensor putus/terbaca 0 kini dibaca sebagai **kering = AMAN** (fail-silent).
   - `analogRead()` adalah nilai **tanpa kalibrasi**, dan rentang `ADC_11db`
     ESP32 adalah **150–3100 mV**, bukan 0–3300 mV seperti yang diasumsikan
     `faAdcToVolts(raw, 3.3f)`.
   - `persistState()` menulis 5 kunci NVS tiap 60 detik tanpa syarat berubah.

## Peta prior art

| Proyek | URL | Lisensi / bintang | Mekanisme yang bisa diambil |
| --- | --- | --- | --- |
| ESP32-Water-Level-Sensor | https://github.com/kane5432/ESP32-Water-Level-Sensor | MIT / 55 | Filter `median` jendela 5; jendela OTA 120 s tiap bangun, lalu tidur 5400 s bila bacaan bagus atau 60 s bila gagal (`watertank-level.yml`). |
| hladinomer-studna-scripty | https://github.com/martinius96/hladinomer-studna-scripty | MIT / 30 | Satu codebase untuk beberapa sensor dan transport (WiFi/LoRa) lewat callback; grafik web 24 jam/7 hari/30 hari. |
| esp32-salt-level-sensor-vl53l0x | https://github.com/kylehendricks/esp32-salt-level-sensor-vl53l0x | MIT / 21 | Penginderaan tanpa kontak menghindari korosi probe — berguna sebagai rujukan, bukan untuk diadopsi. |
| esp32-water-tank-sensor | https://github.com/tomsbasement/esp32-water-tank-sensor | tanpa LICENSE / 20 | Sakelar `input_boolean` "Prevent deep sleep" di HA agar OTA tetap bisa dipasang; kotak cetak dan gland kabel didokumentasikan. |
| water-tank-monitor | https://github.com/g1ibby/water-tank-monitor | MIT / 11 | Penginderaan through-wall tanpa kontak air dan penjelasan eksplisit penggeseran 5 V → 3,3 V. |
| Smart-Water-Level-Monitor | https://github.com/vtoxi/Smart-Water-Level-Monitor | MIT / 3 | `readDistance()` butuh minimal 3 sampel valid, median, lalu `isValid` + `errorCode` (`ERROR_TIMEOUT`, `ERROR_OUT_OF_RANGE`); kalibrasi dua titik di NVS (*sumber kode sudah diperiksa*). |
| FloodAlert-ESP32 | https://github.com/zis3c/FloodAlert-ESP32 | MIT / 0 | `nextFloodAlert(latched, pct, enter, exit)` murni dan 6 tes Unity; status retained + LWT `offline` (*sumber kode sudah diperiksa*). |
| project-flood-detector | https://github.com/Man1shMandal/project-flood-detector | MIT / 1 | Median 3 pembacaan, histeresis dibatasi 25% ambang, watchdog gagal sensor 5 s, riwayat 120 sampel. |
| esp32-mqtt-water-level-alarm | https://github.com/leerikss/esp32-mqtt-water-level-alarm | tanpa LICENSE / 0 | Sensor dinyalakan hanya saat pembacaan lalu dimatikan; tidur hanya setelah ACK MQTT; penekanan pengiriman lewat RTC memory. |
| tepmachcha | https://github.com/DAI-Maker-Lab/tepmachcha | MIT / 19 | Stream gauge sonar open-source dengan desain KiCad untuk peringatan banjir lapangan. |
| DFRobot_EC | https://github.com/DFRobot/DFRobot_EC | LGPL-2.1 / 20 | `readEC(voltage, temperature)` dan kalibrasi dua larutan standar (1413 µS/cm dan 12,88 mS/cm) dengan kompensasi suhu. |
| tentacle | https://github.com/whitebox-labs/tentacle | tanpa LICENSE / 32 | Tiap kanal ukur diisolasi untuk menghilangkan noise dan ground loop pada pengukuran konduktivitas. |
| ESP32 Water Leak Detector | https://esphome.io/cookbook/leak-detector-m5stickc/ | dokumentasi resmi | `esp32_touch` dengan `threshold`, `device_class: moisture`, dan pola napas LED saat terdeteksi. |

Catatan nama: sudah ada repositori `zis3c/FloodAlert-ESP32`. Tidak perlu mengganti
nama FLOODALERT; cukup jaga konsistensi identitas di proposal dan dokumen.

## Ide adopsi, diurutkan

### P0 — tanpa komponen baru, risiko rendah

1. **Ubah sensor gagal menjadi fail-loud.** Pola dari `Smart-Water-Level-Monitor`
   (`isValid`/`errorCode`) dan `project-flood-detector` (watchdog 5 s).
   Tambahkan predikat di `logic.h` yang menolak pembacaan dekat rel bawah/atas,
   lalu tampilkan `SENSOR?` di LCD, bukan `STATUS: AMAN`. Ini **bukan** level
   peringatan baru — hanya status kegagalan pengukuran. Putuskan bersama kelompok
   apakah buzzer ikut berbunyi. Perlu: tes Unity baru dan penyesuaian
   `firmware.test.js` karena `/api/status` dikunci tepat 23 kunci (termasuk `sensor_fault`).

2. **Perbaiki konversi ADC.** Dokumentasi Arduino-ESP32 menyebut `analogRead()`
   mengembalikan nilai *non-calibrated*, sementara `analogReadMilliVolts()`
   calibrated; tabel ESP32 menunjukkan `ADC_11db` ≈ 150–3100 mV
   (https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html).
   Pilih salah satu: pakai `analogReadMilliVolts()`, atau simpan `analogRead()`
   tetapi ubah konversi ke 3100 mV dan tolak bacaan < 150 mV. Perbarui
   `faAdcToVolts`, tes native, dan `docs/calibration.md`. Batas GPIO34 ≤3,3 V
   tetap tidak berubah.

3. **Sebarkan 5 sampel dalam waktu, bukan bertumpuk.** Sekarang 5 `analogRead()`
   diambil berturut-turut dalam beberapa mikrodetik, sehingga median hampir
   tidak meredam noise 50 Hz. Jadwalkan sub-sampel lewat `millis()` dari
   `loop()` (jangan `delay()` — `firmware.test.js` melarangnya). Rujukan pola
   filter: ESPHome `median`, `sliding_window_moving_average`, dan
   `delayed_on_off`
   (https://esphome.io/components/sensor/index.html,
   https://esphome.io/components/binary_sensor/index.html).

### P1 — perlu keputusan dan pembaruan kontrak

4. **NVS hanya saat berubah.** Ganti `persistState()` tiap 60 s dengan dirty flag
   + interval minimum, terutama untuk `e_wh` yang berubah terus. Kunci NVS dan
   nama field tidak boleh diubah tanpa menyentuh `firmware.test.js`.

5. **Lengkapi discovery Home Assistant.** Tambahkan `state_class`: `measurement`
   untuk daya/tegangan/sensor, `total_increasing` untuk energi
   (https://www.home-assistant.io/integrations/sensor/). Dokumentasi resmi juga
   membenahi bentuk pendek `stat_cla`, `avty_t`, `exp_aft`, `json_attr_t`,
   `ent_cat` (https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery);
   ini menghemat ruang buffer 1024 B pada konfigurasi. Jangan menambah entitas:
   jumlah 9 entitas dikunci `mqtt.test.js`.

6. **OTA yang lebih aman.** ESP-IDF menyediakan `app rollback` melalui
   `esp_ota_mark_app_valid_cancel_rollback()` dan
   `esp_ota_mark_app_invalid_rollback_and_reboot()`, tetapi memerlukan ota data
   partition dan `CONFIG_APP_ROLLBACK_ENABLE`
   (https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html).
   ArduinoOTA tidak melakukan ini otomatis. Biaya: tabel partisi berubah dan
   anggaran flash sudah ≈78%, jadi ini perlu keputusan terpisah. alternatif
   murah: penanda "boot baik" setelah beberapa detik stabil + prosedur rollback
   manual. Watchdog (`esp_task_wdt`) bisa dipertimbangkan setelah pola loop
   final.

7. **Praktik lapangan untuk enclosure.** Dari `tomsbasement` dan `tepmachcha`:
   gland kabel, kompartemen elektronik terpisah dari air, dan desiccant.
   Sesuai aturan repo, STL tetap tidak disimpan — cukup perbarui
   `hardware/enclosure/README.md` dan `params.csv` bila ukuran berubah.

### P2 — dicatat sebagai keterbatasan, bukan direktif

- **Eksitasi DC pada probe konduktivitas.** Catatan aplikasi BioLogic menyebut
  polarisasi elektrode "easily eliminated by AC method"
  (https://www.biologic.net/documents/review-and-principles-of-conductivity-measurement-material-science-application-note-2/).
  Untuk demo singkat risikonya kecil, tetapi pemaparan lama menyebabkan drift
  dan korosi. Perbaikan murah: nyalakan satu elektrode dari GPIO cadangan hanya
  saat membaca lalu matikan (pola `leerikss`), atau balik polaritas dua GPIO.
  Ini mengubah pin/BOM/proposal dan harus lewat gate hardware — **jangan**
  dilakukan diam-diam.
- **Jangan** mengganti sensor dengan ultrasonik/ToF/kapasitif: mengubah topik
  fisika praktikum dan BOM.
- **Jangan** meniru level peringatan tiga tingkat dari
  `project-flood-detector`, `delay()`/`pulseIn()` blocking, atau tidur sebelum
  ACK MQTT. Semua bertentangan dengan `AGENTS.md` atau kontrak tes kita.

## Verifikasi setelah adopsi

Jalankan enam perintah di `docs/QUALITY-BAR.md` tanpa mengurangi urutan env
PlatformIO. Yang paling mungkin perlu disesuaikan: `tests/native` (predikat
baru), `tests/repo/firmware.test.js` (23 kunci status, termasuk `sensor_fault`), dan
`tests/repo/mqtt.test.js` (9 entitas dan batas buffer). Compile yang lolos
bukan bukti fisik; kalibrasi ulang ambang dari pengukuran nyata.

## Sumber utama

- Arduino-ESP32 ADC API — https://docs.espressif.com/projects/arduino-esp32/en/latest/api/adc.html
- Home Assistant MQTT discovery — https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery
- Home Assistant sensor state class — https://www.home-assistant.io/integrations/sensor/
- ESP-IDF OTA / app rollback — https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html
- ESPHome sensor filters — https://esphome.io/components/sensor/index.html
- ESPHome binary sensor filters — https://esphome.io/components/binary_sensor/index.html
- ESPHome water leak cookbook — https://esphome.io/cookbook/leak-detector-m5stickc/
- BioLogic, *Review and principles of conductivity measurement* — https://www.biologic.net/documents/review-and-principles-of-conductivity-measurement-material-science-application-note-2/
- Repositori pada tabel di atas (klaim kode diverifikasi langsung pada `vtoxi` dan `zis3c`).
- BoatReporterESP — https://github.com/Robert336/BoatReporterESP (README: https://raw.githubusercontent.com/Robert336/BoatReporterESP/main/README.md)
- smart-drain-flood-warning-system — https://github.com/vivekmpatne/smart-drain-flood-warning-system
- Mircho/tanksensor — https://github.com/Mircho/tanksensor
- watertank-monitor — https://github.com/jcamm3/watertank-monitor
- ByteWaterlevel — https://github.com/Gamer08YT/ByteWaterlevel
- tank-buddy — https://github.com/tank-buddy/tank-buddy
