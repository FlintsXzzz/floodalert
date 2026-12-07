# firmware/

## Responsibility
Lapisan firmware perangkat FLOODALERT. Berisi satu proyek ESP32 (`firmware/FLOODALERT/`)
yang dibangun dua jalur: `arduino-cli` (`sketch.yaml`, profil `floodalert`, FQBN
`esp32:esp32:esp32`) dan PlatformIO (`platformio.ini`, empat env sequential).
Aturan murni dipisahkan ke header tanpa Arduino supaya bisa diuji di host.

## Design
- `firmware/FLOODALERT/FLOODALERT.ino`: lapisan glue perangkat keras (ADC GPIO34,
  GPIO output LED merah/hijau + buzzer, I2C LCD 2004, WiFi STA/AP, mDNS, OTA,
  NVS `Preferences`, `WebServer`, MQTT opsional) memanggil keputusan murni.
- `firmware/FLOODALERT/logic.h`: header C murni `static inline`; pemisahan
  keputusan vs tampilan; dipakai bersama firmware dan `tests/native`.
- `firmware/FLOODALERT/logic4.h`: header murni terpisah (skema empat tingkat
  digital + debouncer + histeresis + jembatan runtime), diuji `tests/native`
  `test_logic4`/`test_level_sampling`, di-include firmware hanya pada build
  `FLOODALERT_MODE_4LEVEL` (langsung oleh sketch, dan oleh `status_json.h` di
  dalam guard yang sama). Catatan pemetaan apa adanya; lihat batasan
  satu-tingkat-peringatan di `AGENTS.md`.
- `firmware/FLOODALERT/mqtt.h`: integrasi MQTT + Home Assistant discovery,
  seluruhnya di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.
- `firmware/FLOODALERT/web_ui.h`: dashboard statis + chart, literal `R"slx(...)"`
  `PROGMEM`, tanpa CDN; baris `function` diindentasi satu spasi untuk `ino2cpp`.
- Build kedua jalur memakai pustaka LCD berbeda: `LiquidCrystal I2C` (arduino-cli)
  vs `LiquidCrystal_I2C` (PlatformIO); jangan disamakan.

## Flow
`loop()` non-blok tanpa `delay()`; pipeline sensor→keputusan→keluaran:
`analogRead(PIN_SENSOR)` → `faSampleWindow*` (median 5) → `faApplySensorPolarity`
→ `faAdcToVoltsCalibrated` + `faSensorValid` (sensor_fault) → `faWetDecision`
histeresis `SENSOR_ON`/`SENSOR_OFF` (disimpan NVS `sensor_on`/`sensor_off`,
`delay_s`, `mode`) → `faOutputPolicy` → LED/buzzer + `FaLcdState`
`faLcdChooseState`. Dashboard `/api/status` 20 kunci; `/api/config` +
`/api/override` POST-only dengan `faOriginAllowed` + token `faTokenEquals`;
histori ring `HIST_LEN` = 60. WiFi tanpa `secrets.h` jatuh ke AP `FLOODALERT-XXXX`
dengan sandi acak per perangkat NVS `ap_pass` (128-bit hex; bukan turunan MAC;
dicetak hanya ke Serial) atau `FLOODALERT_AP_PASS` yang lolos `faValidApPass`.
Konfigurasi lewat `firmware/FLOODALERT/secrets.example.h` → `secrets.h`
(di-gitignore) dan `build_flags`; OTA bertanda tangan opsional lewat
`firmware/FLOODALERT/public_key.example.h` → `public_key.h` (di-gitignore,
kunci publik saja). Build/verifikasi per `docs/QUALITY-BAR.md`.

## Integration
Konsumen: `tests/native`, `tests/repo`, CI `.github/workflows/ci.yml`.
Sumber kebenaran perilaku: `proposal_FLOODALERT_Kelompok_2.md`, `AGENTS.md`.
Pengembangan enclosure terpisah di `hardware/enclosure/`. Dokumentasi
`docs/calibration.md`, `docs/lcd-ascii-ui.md`, `docs/QUALITY-BAR.md`.

## Directory Map

| Directory | Responsibility | Link |
|-----------|----------------|------|
| `firmware/FLOODALERT/` | Inti firmware ESP32 FLOODALERT | [View Map](FLOODALERT/codemap.md) |
