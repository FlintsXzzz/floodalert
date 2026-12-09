# firmware/FLOODALERT/

## Responsibility

Inti firmware ESP32 DevKit untuk alat peraga peringatan ketinggian air. Sketch
`FLOODALERT.ino` adalah lapisan perangkat keras (ADC, GPIO, I2C, WiFi, HTTP),
sedangkan aturan murni hidup di `logic.h` tanpa dependensi Arduino supaya bisa
ditest di host. Firmware membaca sensor konduktivitas, memutuskan basah/kering
dengan histeresis, menyalakan LED/buzzer, merender LCD 2004, melayani dashboard
HTTP, menyimpan kalibrasi ke NVS, dan menyediakan OTA serta MQTT opsional.
Mode default satu tingkat peringatan saja: normal atau bahaya; mode 4-level
opsional (`FLOODALERT_MODE_4LEVEL`, ADR-0002) membaca pin level sesuai profil
`pin_profile.h` (default GPIO32–35, MiniKit GPIO25/18/27/32) via `logic4.h`.

## Design

- Pemisahan murni vs glue: `logic.h` berisi helper `static inline` (tanpa
  Arduino) yang dipakai bersama oleh `FLOODALERT.ino` dan `tests/native`;
  keputusan tidak pernah diambil oleh tampilan. `mqtt.h` di-include di akhir
  `FLOODALERT.ino`, setelah global dan `captureStatus` tersedia. Serialisasi
  status payload ada di `status_json.h` (bebas Arduino, diuji native).
- Jendela sampel tetap `FaSampleWindow` (5 sampel) dengan
  `faSampleWindowPush`/`faSampleWindowReady`/`faSampleWindowMedian` dan
  `faMedian5`; `raw` hanya diperbarui setelah jendela penuh. Polaritas bisa
  dibalik via `faApplySensorPolarity(raw, FLOODALERT_SENSOR_INVERT)`.
- Histeresis `faWetDecision(raw, on, off, wasWet)` memakai ambang `sensorOn`/
  `sensorOff` dari kalibrasi (contoh `SENSOR_ON_EXAMPLE` = 2600,
  `SENSOR_OFF_EXAMPLE` = 2210, selisih 15%). `faValidThreshold` membatasi
  selisih 10-20% dan rentang 12-bit `FA_ADC_MAX` = 4095.
- `FaOutputs` dari `faOutputPolicy(wet, alarm, mode, sensorFault)` adalah satu
  sumber untuk LED merah/hijau dan buzzer; gangguan sensor menekan hijau, bukan
  peringatan. `FaMode` = `FA_MODE_AUTO`/`FA_MODE_SILENT`/`FA_MODE_TEST`.
- Mode 4-level murni di `logic4.h` (filter kanal `faLevelFilterUpdate`,
  polaritas `faInputActive`, `faLevelFault`, label/bar level); glue pin,
  kanal, dan `sampleLevels()` ada di `level_sampling.h`. State bersama di ino
  berawalan `level` (`levelActive`, `levelWater`, `levelStatus`, `lastLevelMs`).
- Mesin status LCD murni: enum `FaLcdState` dan `faLcdChooseState(alarm, fault,
  samplesSeen, setupDone, elapsedMs)`. Prioritas: alarm > sensor rusak >
  monitor > info > splash/boot. `faLcdElapsedMs` mempercepat animasi dengan
  `FLOODALERT_BOOT_FAST` atau melewatinya dengan `FLOODALERT_BOOT_SKIP`.
  `faPadRow`, `faLcdArtRow`, `faLcdProgressBar`, `faLcdSpinnerChar` menjamin
  tiap baris tepat 20 karakter. `lcdCommitRow` memakai cache agar baris
  identik tidak ditulis ulang.
- `loop()` non-blok: tidak ada `delay()`; semua periodik dipacu oleh `millis()`
  (`ADC_SUBSAMPLE_MS`, `SENSOR_SAMPLE_MS`, `HIST_SAMPLE_MS`, `LCD_REFRESH_MS`,
  `LCD_ANIM_MS`, `SAVE_MS`).
- Hardening HTTP: `faOriginAllowed` mencocokkan skema + authority secara
  persis, `faTokenEquals` bersifat constant-time, `faAuthBackoffMs` membatasi
  percobaan, `ACTION_GATE_MS` = 300 UL membatasi aksi, `ACTION_GATE_MS`
  diterapkan setelah validasi argumen.
- HTML dashboard disimpan sebagai literal `R"slx(...)"` bernama `INDEX_HTML`
  (literal pertama) dan `CHART_HTML` di `web_ui.h`; baris `function` di JS
  diindentasi satu spasi agar `ino2cpp` tidak mengira prototipe C++.

### Mesin status murni (`logic.h`, kunci hanya untuk Serial)

- Sensor: `FA_SENSOR_VALID` (`valid`) / `FA_SENSOR_FAULT` (`fault`);
  `faNextSensorState(current, raw)` tanpa memori mengikuti `faSensorValid`.
- Alarm: `FA_ALARM_IDLE`/`FA_ALARM_ACTIVE`/`FA_ALARM_HOLD`;
  `faNextAlarm(data, wet, mode, delayS, now)`: trigger (`wet` atau TEST)
  -> ACTIVE dengan `lastWetMs = now`; tanpa trigger dan
  `now - lastWetMs >= delayS * 1000` -> IDLE; selain itu HOLD.
  `.ino` menurunkan `alarmOn = state != IDLE`; fault bukan input.
- Jaringan: `FA_NET_CONNECTING`/`FA_NET_STA`/`FA_NET_AP`;
  `faNextNetState(current, connected, timedOut)`: CONNECTING + connected
  -> STA, + timedOut -> AP, CONNECTING lain tetap; STA/AP terminal pada
  proyeksi ini. `.ino` mempertahankan `NetState` dan semua efek samping
  radio/mDNS/AP.
- Persistensi: `FA_PERSIST_CLEAN`/`DIRTY`/`SAVING`;
  `faNextPersist(data, onChanged, offChanged, delayChanged, modeChanged,
  now, saveMs)`: flag kotor diganti dari perbandingan cermin, jatuh tempo
  -> SAVING (epoch = now, flag dibersihkan) lalu CLEAN pada panggilan
  berikutnya. `.ino` tetap pemilik `Preferences`, cermin `persisted*`, dan
  gerbang 60 detik; `persistState()` menulis hanya kunci yang berubah.
- Auth: `FA_AUTH_OPEN` (`open`) / `FA_AUTH_BLOCKED` (`blocked`);
  `faNextAuthState(current, authSuccess, now, blockedUntilMs)`: sukses atau
  deadline terlewati (selisih bertanda 32-bit) -> OPEN, selain itu BLOCKED.
  `.ino` tetap pemilik pencacah gagal dan `faAuthBackoffMs`;
  `authAllowedNow(ip)` per-IP (sejak integrasi main) mendelegasikan ke proyeksi ini per slot `blockedUntilMs`.
- OTA (B-lite): `FA_OTA_DISABLED`/`IDLE`/`IN_PROGRESS` (`in_progress`)/
  `ERROR`; `faNextOtaState(current, enabled, startEvent, endEvent,
  errorEvent)`: !enabled -> DISABLED, error -> ERROR (terkunci sampai
  start berikutnya), end -> IDLE, start -> IN_PROGRESS. `.ino` mendaftarkan
  callback flag-only `onStart`/`onEnd`/`onError` (lambda untuk onError),
  tanpa `onProgress`; flag dikonsumsi sekali di `otaHandle()`. Perilaku
  callback di perangkat adalah hardware gate (butuh satu putaran OTA nyata).
- MQTT: `FA_MQTT_OFF`/`BACKOFF`/`CONNECT`/`CONNECTED`;
  `faNextMqttState(current, enabled, configured, connected,
  backoffElapsed)`: !enabled/!configured -> OFF, connected -> CONNECTED,
  selain itu elapsed ? CONNECT : BACKOFF. `mqtt.h` (dalam macro) tetap
  pemilik PubSubClient, jendela backoff (`faMqttShouldAttempt` tidak
  berubah), dan publish.
- Helper dipertahankan apa adanya: `FaSampleWindow`, ring `HistSample`,
  gerbang `ACTION_GATE_MS`, `faOutputPolicy`, `FaMode`/`faModeKeyFor`,
  `FaLcdState`, dan `BootPhase` di atas. Semua `fa...StateKey()` hanya
  untuk log Serial; tidak ada kunci baru di `/api/status`. Tidak ada UI
  baru dan tidak ada klaim hardware dari tabel ini.

## Flow

- Sensor masuk: `loop()` setiap `ADC_SUBSAMPLE_MS` memanggil
  `analogRead(PIN_SENSOR)` (GPIO34) ke `faSampleWindowPush`; setelah penuh,
  `raw = faApplySensorPolarity(faSampleWindowMedian(&adcWindow),
  FLOODALERT_SENSOR_INVERT)`.
- Keputusan: `sampleSensor()` setiap `SENSOR_SAMPLE_MS` menghitung
  `volts` lewat `faAdcToVoltsCalibrated(raw, FA_ADC_MIN_MV, FA_ADC_MAX_MV)`,
  `sensorFault = !faSensorValid(raw)`, `wet = faWetDecision(...)`. Alarm
  menyala jika `mode == FA_MODE_TEST` atau `wet`, dan padam setelah
  `delayS` detik tanpa basah; `faOutputPolicy` menghasilkan `redOn`/
  `greenOn`/`buzzerOn` yang ditulis ke GPIO26/27/25 via `digitalWrite`.
- Mode 4-level: `sampleLevels()` setiap `LEVEL_SAMPLE_MS` (50 ms) membaca
  pin level profil `pin_profile.h` (kanal strobo memakai jendela pulsa,
  kanal lain debounce 3 sampel), lalu menjembatani
  `wet`/`alarmOn`/`sensorFault` untuk
  LCD/status/MQTT yang sama — tanpa `digitalWrite`;
  LED level dan buzzer milik hardware papan indikator.
- LCD: `refreshLcd()` memilih state dengan `faLcdChooseState`, merender
  `STATUS: AMAN` / `AIR TINGGI!`, `!! SENSOR FAULT !!`, atau layar boot
  (`FA_LCD_SPLASH`, `FA_LCD_LOGO`, `FA_LCD_BOOT`, `FA_LCD_DIAGNOSTIC`,
  `FA_LCD_SENSOR_INIT`, `FA_LCD_READY`), lalu `faPadRow` + `lcdCommitRow`.
- Riwayat: `sampleHistory()` tiap `HIST_SAMPLE_MS` mengisi ring buffer
  `HistSample` sepanjang `HIST_LEN` = 60; dipakai `/api/history` (JSON) dan
  `/api/export` (CSV). Tidak ada pengukuran daya/energi di firmware.
- Web: `WebServer server(80)` dengan rute `/`, `/api/status`, `/api/config`,
  `/api/override`, `/api/history`, `/api/export`, `/chart`.
  `faStatusJsonRender` di `status_json.h` menyusun 20 kunci (termasuk
  `sensor_fault`) untuk `/api/status` dari snapshot `captureStatus()`, plus
  alias `led_red`/`led_green` saat dipakai MQTT.
  `/api/config` hanya memutasi lewat POST (405 "Metode harus POST");
  `/api/override` juga POST-only. Enrolmen token lewat POST `/` dengan arg `t`,
  menetapkan cookie `floodalert_auth` HttpOnly SameSite=Strict. Origin yang
  dikirim harus lolos `originAllowed()`/`faOriginAllowed` atau ditolak
  "Origin ditolak".
- MQTT (kompilasi dengan `FLOODALERT_ENABLE_MQTT` + `FLOODALERT_BROKER`):
  `mqttInit(nodeId)` dari `setup()` (`faMqttConfigured` menolak broker
  kosong/placeholder `GANTI_BROKER`; broker TEST-NET-1 `192.0.2.10` dua kali
  hanya uji kompilasi CI, bukan produksi), lalu `mqttLoop()` dipanggil
  tiap `loop()` tetapi no-op kecuali `netState == NET_STA`. `faMqttConnect()`
  memasang LWT "offline"/"online", kredensial `FLOODALERT_MQTT_USER` +
  `FLOODALERT_MQTT_PASS` keduanya-atau-tidak, `faMqttAnnounce()` mengirim
  7 entitas discovery dari `faMqttEntities()` secara retained, lalu telemetry
  `faStatusJsonRender(..., true)` tiap `FA_MQTT_PUBLISH_MS` = 2000 UL. Backoff
  `faMqttNextBackoffMs` dibatasi `FA_MQTT_BACKOFF_CAP_MS`. TLS opsional
  `FLOODALERT_MQTT_TLS` (`WiFiClientSecure`, CA wajib `FLOODALERT_MQTT_CA_CERT`,
  `setCACert`, tanpa bypass CA/`setInsecure`; default port 1883, TLS 8883,
  `FLOODALERT_MQTT_PORT` override; `FA_MQTT_BUFFER_SIZE` 1536).
- NVS: namespace `floodalert`, kunci `sensor_on`, `sensor_off`, `delay_s`,
  `mode`, `token`, `enrolled`, `ap_pass`; `persistState()` memakai bayangan
  `persistedOn`/`persistedOff`/`persistedDelay`/`persistedMode` agar hanya
  nilai berubah yang ditulis (tiap `SAVE_MS`). Token acak 128-bit (32 hex)
  dihasilkan `faSecureRandom` (`esp_fill_random` dengan
  `bootloader_random_enable`/`bootloader_random_disable`, tidak fallback
  MAC/ter-fixed) + `faBytesToHex`, disimpan sekali NVS `token`, tidak dicetak
  ke Serial maupun LCD; `FLOODALERT_TOKEN` bila lolos `faValidConfiguredToken`
  (cookie-safe 32..64, bukan sama dengan sandi OTA) + `enrolled`. Sandi AP
  acak per perangkat disimpan NVS `ap_pass`. NVS namespace `floodalert`
  (plaintext); token bukan pengganti TLS.
- WiFi/OTA: jika `FLOODALERT_SSID` kosong atau STA gagal dalam
  `STA_TIMEOUT_MS` = 20000 UL, `startAccessPoint()` membuat SSID
  `FLOODALERT-%04X` (`FLOODALERT-XXXX`, 4 digit hex terakhir MAC);
  `netState = NET_AP`. Sandi AP dari `initApPass()`, BUKAN dari
  `faFormatMacToken`: `FLOODALERT_AP_PASS` bila lolos `faValidApPass`
  (8..63 ASCII printable, tidak satu karakter berulang); jika absent/lemah,
  128-bit acak (`faSecureRandom` + `faBytesToHex`, 32 hex) disimpan NVS kunci
  `ap_pass`, persisten; sandi tidak turunan MAC, tidak konstanta publik;
  dicetak HANYA ke Serial lokal untuk provisioning; trusted LAN, tidak TLS.
  `faFormatMacToken` (48-bit MAC → 12 hex, `static inline`, diuji native)
  hanya formatter MAC di `logic.h`, tidak dipakai untuk sandi AP; id MQTT
  terpisah `faMqttDeviceId`. `registerMdns()` mendaftar `floodalert.local`.
  Jika `FLOODALERT_OTA_PASS` valid (`faValidOtaPass`: 12..64 karakter,
  >=3 dari 4 kelas, tidak satu karakter berulang, tidak sama dengan token
  dashboard), `otaSetup()` menjalankan ArduinoOTA di port 8266 dan
  `otaHandle()` memanggil `ArduinoOTA.handle()` di `loop()`. Sandi OTA memberi
  integritas BUKAN autentisitas. OTA bertanda tangan opsional:
  `FLOODALERT_OTA_SIGNED` + build flag `-DUPDATE_SIGN` + `public_key.h`
  (kunci PUBLIK saja; `__has_include`; `PUBLIC_KEY`/`PUBLIC_KEY_LEN` DER SPKI
  RSA; `UpdaterRSAVerifier` SHA-256); fail-closed bila `public_key.h` hilang
  atau `-DUPDATE_SIGN` tidak diset. Kunci privat disimpan aman di luar repo;
  tidak ada secret output.

## Integration

- Dependensi: Arduino core ESP32, `Wire`, `WiFi`, `WebServer`, `ESPmDNS`,
  `Preferences`, `LiquidCrystal_I2C`, `ArduinoOTA` (jika OTA), `PubSubClient`
  (jika MQTT). `logic.h` hanya memakai header C standar.
- Konsumen: `tests/native` mengompilasi `logic.h` di host; tes repo menjaga
  kontrak pin, kunci NVS, 20 kunci `/api/status`, dan ukuran literal HTML.
- `platformio.ini` memiliki empat env: `esp32dev`, `esp32dev-mqtt`,
  `esp32dev-ota`, `esp32dev-mqtt-ota`; yang MQTT memakai
  `FLOODALERT_BROKER='"192.0.2.10"'` (TEST-NET-1 untuk uji kompilasi).
  `sketch.yaml` mendefinisikan profil `arduino-cli` `floodalert` dengan
  `esp32:esp32:esp32` dan pustaka versi tetap.
- `secrets.example.h` adalah templat untuk `secrets.h` (di-gitignore);
  semua define sengaja dikomentari. Placeholder: `FLOODALERT_SSID`,
  `FLOODALERT_PASS`, `FLOODALERT_TOKEN`, `FLOODALERT_AP_PASS`,
  `FLOODALERT_OTA_PASS`, `FLOODALERT_OTA_SIGNED`, `FLOODALERT_ENABLE_MQTT`,
  `FLOODALERT_BROKER`, `FLOODALERT_MQTT_USER`, `FLOODALERT_MQTT_PASS`,
  `FLOODALERT_MQTT_TLS`, `FLOODALERT_MQTT_CA_CERT`, `FLOODALERT_MQTT_PORT`,
  `FLOODALERT_AUTH_PUBLIC_READS`, `FLOODALERT_COOKIE_SECURE`,
  `FLOODALERT_SENSOR_INVERT`. Tanpa `secrets.h`, firmware tetap build dan
  jatuh ke AP fallback.

### Per-file

- `FLOODALERT.ino`: glue hardware, konfigurasi pin, NVS, WiFi/AP (`initApPass`
  + `startAccessPoint`), `faSecureRandom` (`esp_fill_random` +
  `bootloader_random_enable`/`bootloader_random_disable`), mDNS, OTA
  (`otaSetup`/`otaHandle`, OTA bertanda tangan opsional), rute HTTP, sampling
  ADC, output GPIO, refresh LCD, dan `setup()`/`loop()`.
- `logic.h`: logika murni tanpa Arduino - ADC, median-5, histeresis basah,
  kebijakan output, mode, auth/token/cookie, `faValidConfiguredToken`,
  `faValidApPass`, `faValidOtaPass`, `faFormatMacToken`, `faMqttDeviceId`,
  `faBytesToHex`, origin check, topik dan entitas MQTT, serta state machine
  dan seni ASCII LCD.
- `logic4.h`: header murni terpisah untuk skema empat tingkat digital
  (`FA_NORMAL`, `FA_WASPADA`, `FA_SIAGA`, `FA_BAHAYA`), `FaDebouncer`,
  `FaLevelHysteresis`, dan `faAlarmOutputs`; di-include `FLOODALERT.ino`
  hanya di bawah `FLOODALERT_MODE_4LEVEL` (dan oleh `level_sampling.h`).
- `level_sampling.h`: glue mode 4-level (peta pin `LEVEL_PINS`, kanal
  `LevelChannel`, `sampleLevels()`); di-include `FLOODALERT.ino` setelah
  global bersama, isinya kosong tanpa `FLOODALERT_MODE_4LEVEL`.
- `mqtt.h`: integrasi MQTT/Home Assistant, seluruhnya di dalam
  `#if defined(FLOODALERT_ENABLE_MQTT)`; `mqttInit`, `faMqttAnnounce`,
  `faMqttConnect`, `mqttLoop`.
- `web_ui.h`: blob HTML `INDEX_HTML` dan `CHART_HTML` sebagai literal
  `R"slx(...)"` (`PROGMEM`), tanpa CDN.
- `secrets.example.h`: templat define kredensial dan opsi kompilasi; semua
  define sengaja dikomentari.
- `public_key.example.h`: templat kunci PUBLIK untuk OTA bertanda tangan;
  salin ke `public_key.h` (di-gitignore; hanya kunci publik; kunci produksi
  tidak dibuat/disimpan repo ini; kunci privat aman di luar repo);
  `PUBLIC_KEY` + `PUBLIC_KEY_LEN` (DER SPKI RSA); aktif bila
  `FLOODALERT_OTA_SIGNED` + `-DUPDATE_SIGN` + `public_key.h`.
- `platformio.ini`: empat env build serta `lib_deps` dan `build_flags`.
- `sketch.yaml`: profil `arduino-cli` untuk build reprodusibel.
