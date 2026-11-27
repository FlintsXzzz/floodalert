# FLOODALERT Full Parity Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bring the `floodalert` repository to SMARTLUX-level completeness — quality contract, firmware, native tests, dashboard/API, enclosure, CI, and synced documentation — using FLOODALERT content only.

**Architecture:** First put the working contract inside the repo (`AGENTS.md`, `docs/QUALITY-BAR.md`, `/build-floodalert`) so future agents need no repeated prompt. Then port SMARTLUX engineering patterns into FLOODALERT-specific code: pure decision logic with Unity tests, an ESP32 sketch with LCD/INA219, opt-in OTA/MQTT, a parametric enclosure, and repo/CI guards that reject SMARTLUX leftovers.

**Tech Stack:** Arduino C++ on ESP32 DevKit (arduino-cli 1.6.0, PlatformIO Core 6.2.0, `espressif32@8.0.0`), Unity native tests (`platform = native`), Node.js 24 `node --test`, OpenSCAD, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-27-floodalert-full-parity-design.md`

## Global Constraints

- Repo root: `/mnt/c/Users/Hype/Documents/Github/floodalert`; SMARTLUX repo is read-only reference at `/mnt/c/Users/Hype/Documents/Github/smartlux`.
- One alarm level only. States are wet/dry; no warning/danger tiers.
- Hysteresis uses `SENSOR_ON` and `SENSOR_OFF`; gap is 10–20% of `SENSOR_ON`. Example values are labelled as examples and overridden by calibration + NVS. `batasAir = 1500` is never used.
- LCD is mandatory, I²C only (0x27/0x3F), GPIO21 SDA / GPIO22 SCL. A 16-pin parallel LCD is a hardware stop gate; no second firmware variant.
- SDA/SCL pull-up voltage must be checked before power: ≤3.6 V (use 3.3 V adapter, remove pull-ups, or level-shift).
- Exactly one regulated 5 V source; USB, 5 V and 3V3 inputs are mutually exclusive; never feed 5 V into GPIO34 or 3V3.
- Pin map: GPIO34 sensor ADC (input only, ≤3.3 V), GPIO26 red LED via 220 Ω, GPIO27 green LED via 220 Ω, GPIO25 buzzer (active-HIGH vs active-LOW must be verified; add driver transistor if current exceeds pin rating).
- INA219 high-side on the 5 V rail, address 0x40 sharing I²C with LCD, 0.1 Ω shunt, `setCalibration_32V_2A()` (not 400 mA: ESP32 WiFi peaks exceed it). If absent, firmware continues without measurement and reports it in status.
- `/api/status` has exactly these 22 keys: `sensor_raw`, `sensor_v`, `wet`, `alarm`, `led`, `buzzer`, `sensor_on`, `sensor_off`, `lcd`, `lcd_addr`, `uptime_s`, `e_wh`, `p_mw`, `mode`, `delay_s`, `boot_phase`, `i2c_devices`, `wifi_state`, `token_required`, `ota_enabled`, `mqtt_enabled`, `hist_len`.
- MQTT/HA has exactly 9 entities: `alarm`, `wet`, `sensor_raw`, `sensor_v`, `led_red`, `led_green`, `buzzer`, `power_mw`, `energy_wh`.
- NVS keys: `e_wh`, `sensor_on`, `sensor_off`, `delay_s`, `mode`.
- Four PlatformIO envs: `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, `esp32dev-mqtt-ota`. Flash ceiling 90%. PROGMEM: `INDEX_HTML` ≤8192 B, `CHART_HTML` ≤4096 B.
- OTA and MQTT are compile-time opt-in, never default. OTA password is its own secret ≥8 chars, never the dashboard token.
- Keep `[Isi]` and the escaped `\\[TEMPAT LOGO RESMI SEKOLAH\\]` placeholder unfilled; guard must accept the escaped form.
- No SMARTLUX leftovers anywhere in the repo: no LDR, PIR, MOSFET, OLED, BH1750, `SLX_*`, `smartlux` topics/URLs, or old endpoints in FLOODALERT files.
- All new user-facing prose is Indonesian. No physical measurement claim until a real prototype is measured.

## Review Focus

- Inverted sensor output (some modules go LOW when wet): `faApplySensorPolarity()` and both polarity paths get assertions in Task 2; firmware exposes a compile-time invert switch checked by Task 5.
- Boundary chatter around the threshold: `faWetDecision()` state-retention tests at exactly `SENSOR_ON`/`SENSOR_OFF` and the 10–20% gap test live in Task 2.
- LCD electrical/interface mismatch (5 V pull-ups, 16-pin variant): Task 1 puts the stop gate in `AGENTS.md`/`docs/QUALITY-BAR.md`; Task 5 adds a repo test asserting the gate text and I²C-only wiring exist.
- INA219 missing and WiFi current peaks above 400 mA: Task 2 tests energy math; Task 3 uses 32V/2A calibration with graceful degradation; Task 5 repo test pins both.
- Auth bypass and double-tap replay on state-changing endpoints: Task 2 tests token/cookie helpers; Task 3 gates `/api/config` and reset-style endpoints with token + 300 ms rate limit while `/api/status` stays public; Task 5 repo test pins it.

---

### Task 1: Quality contract, pre-flight guards, and RAB baseline

**Files:**
- Rewrite: `AGENTS.md`
- Create: `docs/QUALITY-BAR.md`, `.opencode/command/build-floodalert.md`
- Modify: `.gitignore`, `.github/workflows/ci.yml`, `proposal_FLOODALERT_Kelompok_2.md`

**Interfaces:**
- Consumes: existing CI `proposal-guard` job; existing proposal BOM at §3.2/§3.11.
- Produces: `AGENTS.md` contract read by every later task; `docs/QUALITY-BAR.md` commands; `/build-floodalert` entry point; guard accepting escaped logo placeholder and new RAB values.

- [ ] **Step 1: Rewrite `AGENTS.md` as the auto-read contract**

Include: what the repo is; the locked constraints from Global Constraints; mandatory order (contract → logic tests → firmware → CI → enclosure → docs); definition of done with the six verification commands; explicit pointer to `docs/QUALITY-BAR.md` and `/build-floodalert`. Remove the current "proposal only, no firmware/build/test" wording and replace it with the actual firmware/test layout. Keep statements in Indonesian.

- [ ] **Step 2: Write `docs/QUALITY-BAR.md`**

List each verification command with pass condition and the artifact that proves it: proposal guard, `arduino-cli compile`, four `pio run` envs (run sequentially to avoid build-dir races on the WSL mount), `pio test`, `node --test`, hardware gates (LCD photo, ≤3.6 V SDA/SCL, one 5 V source, buzzer polarity, threshold calibration), and "compile is not physical proof".

- [ ] **Step 3: Write `.opencode/command/build-floodalert.md`**

Only an instruction to follow `AGENTS.md` then `docs/QUALITY-BAR.md` in order, with no extra rules and no new skill.

- [ ] **Step 4: Fix `.gitignore` before any firmware exists**

Add `firmware/FLOODALERT/secrets.h`, `firmware/FLOODALERT/.pio/`, `firmware/FLOODALERT/build/`. Keep existing SMARTLUX entries untouched.

- [ ] **Step 5: Fix and extend the proposal guard**

Replace `grep -F '[TEMPAT LOGO RESMI SEKOLAH]'` with a check that accepts either escaped or literal form, e.g. `grep -qE 'TEMPAT LOGO RESMI SEKOLAH'`. Change the RAB expectations from `Rp168.000`/`Rp203.000` to `Rp193.000`/`Rp228.000`. Keep BAB I–V, `[Isi]`, no `†L`, no CJK, and max line length checks.

- [ ] **Step 6: Update the proposal BOM/RAB to include INA219**

Add one `INA219 CJMCU-219` row at Rp25.000 in §3.2; set electronics subtotal Rp193.000 and total Rp228.000 in §3.2 and §3.11; keep the no-LCD range note. Do not touch the two base64 image lines in the SMARTLUX proposal (different file); this proposal has no embedded images.

- [ ] **Step 7: Verify**

Run the local guard commands from `.github/workflows/ci.yml` against the proposal. Expected: PASS. Confirm `.gitignore` contains all three new paths with `grep -n 'FLOODALERT' .gitignore`.

- [ ] **Step 8: Commit**

`git add AGENTS.md docs/QUALITY-BAR.md .opencode/command/build-floodalert.md .gitignore .github/workflows/ci.yml proposal_FLOODALERT_Kelompok_2.md && git commit -m "docs: put FLOODALERT quality contract in repo"`

---

### Task 2: Pure decision logic and native Unity tests

**Files:**
- Create: `firmware/FLOODALERT/logic.h`, `tests/native/platformio.ini`, `tests/native/test/test_logic/test_logic.cpp`

**Interfaces:**
- Consumes: locked thresholds/hysteresis constraints from Task 1.
- Produces: all `fa*` helpers below; `tests/native/test/test_logic/test_logic.cpp` with the exact test names listed. Task 3 includes `logic.h` from the sketch.

- [ ] **Step 1: Write failing tests first (RED)**

In `tests/native/test/test_logic/test_logic.cpp` add Unity tests named exactly `test_fa_clamp_adc`, `test_fa_median5`, `test_fa_adc_to_volts`, `test_fa_apply_sensor_polarity`, `test_fa_wet_decision_hysteresis`, `test_fa_valid_threshold`, `test_fa_valid_delay_seconds`, `test_fa_energy_increment_wh`, `test_fa_auth_helpers`, `test_fa_mode_helpers`, `test_fa_mqtt_contract`. Assert:
  - `faClampAdc(-5) == 0`, `faClampAdc(4095) == 4095`, `faClampAdc(5000) == 4095`.
  - `faMedian5` with samples `{10, 40, 20, 30, 25}` returns 25 and with `{1, 2, 3, 4}` returns 3 (upper middle for even counts).
  - `faAdcToVolts(4095, 3.3f)` is 3.3 within 0.001; `faAdcToVolts(0, 3.3f) == 0`.
  - `faApplySensorPolarity(100, false) == 100`, `faApplySensorPolarity(100, true) == 3995`.
  - `faWetDecision`: dry at 0 with on=2000/off=1800 stays dry; raw=2000 becomes wet; raw=1900 stays wet; raw=1799 becomes dry; raw=1999 from dry stays dry.
  - `faValidThreshold(2000, 1800) == true` (10%), `faValidThreshold(2000, 1600) == false` (20% is boundary — accept 2000/1600 as true), `faValidThreshold(1800, 2000) == false`, `faValidThreshold(5000, 100) == false`.
  - `faValidDelaySeconds(5)`, `(200)` true; `(4)`, `(201)` false.
  - `faEnergyIncrementWh(5.0f, 100.0f, 1000UL)` is 5*0.1/3600 within 1e-9; zero dt returns 0.
  - `faFormatMacToken` produces 12 lowercase hex chars; `faTokenEquals` is exact; `faValidCookieValue` rejects separators and overlong input; `faFindCookieValue` extracts `floodalert_auth=abc` from a cookie header.
  - `faParseMode("auto") == FA_MODE_AUTO`, `faModeKeyFor(FA_MODE_SILENT)` equals `silent`, `faCycleModeValue(FA_MODE_TEST) == FA_MODE_AUTO`.
  - `faMqttEntities` returns exactly 9 entities whose IDs are `alarm`, `wet`, `sensor_raw`, `sensor_v`, `led_red`, `led_green`, `buzzer`, `power_mw`, `energy_wh`; `faMqttNextBackoffMs(0) == 2000` and doubles up to a cap; `faMqttTopic` prefix defaults to `floodalert`/`homeassistant`.

- [ ] **Step 2: Run tests to confirm RED**

Run `pio test -d tests/native -e native`. Expected: compile failure naming the missing `fa*` symbols.

- [ ] **Step 3: Create `tests/native/platformio.ini`**

Mirror SMARTLUX: `platform = native`, Unity via `test_framework = unity`, `build_flags = -DUNITY_INCLUDE_DOUBLE -std=c++17`, `test_dir = test`. No Arduino dependency.

- [ ] **Step 4: Implement `firmware/FLOODALERT/logic.h`**

Pure C++ header (only `math.h`, `stdarg.h`, `stddef.h`, `stdint.h`, `stdio.h`, `string.h`). Signatures:
  - `int faClampAdc(int raw)`
  - `int faMedian5(const int *samples, int n)`
  - `float faAdcToVolts(int raw, float vref)`
  - `int faApplySensorPolarity(int raw, bool invert)`
  - `bool faWetDecision(int raw, int on, int off, bool wasWet)`
  - `bool faValidThreshold(int on, int off)`
  - `bool faValidDelaySeconds(int seconds)`
  - `double faEnergyIncrementWh(float volts, float milliAmps, unsigned long dtMs)`
  - `void faFormatMacToken(uint64_t mac, char *out, size_t size)`
  - `bool faTokenEquals(const char *a, const char *b)`
  - `bool faValidCookieValue(const char *value, size_t maxLen)`
  - `bool faFindCookieValue(const char *header, const char *name, char *out, size_t size)`
  - `enum FaMode { FA_MODE_AUTO = 0, FA_MODE_SILENT = 1, FA_MODE_TEST = 2 };` plus `static_assert` pinning those values
  - `int faParseMode(const char *text)`, `const char *faModeKeyFor(int mode)`, `int faCycleModeValue(int mode)`
  - `bool faMqttConfigured(const char *broker)`, `void faMqttDeviceId(uint64_t mac, char *out, size_t size)`
  - `enum FaMqttTopicKind { FA_MQTT_TELE = 0, FA_MQTT_DISCOVERY = 1, FA_MQTT_LWT = 2 }`
  - `void faMqttTopic(int kind, const char *node, const char *id, char *out, size_t size, const char *prefix = "floodalert", const char *discoveryPrefix = "homeassistant")`
  - `bool faMqttShouldAttempt(uint32_t now, uint32_t last, uint32_t backoff)`, `uint32_t faMqttNextBackoffMs(unsigned int failures)`
  - `struct FaMqttEntity { const char *id; const char *name; const char *deviceClass; const char *unit; const char *valueTemplate; };`
  - `const FaMqttEntity *faMqttEntities(size_t *count)`
  - `size_t faAppendf(char *buf, size_t size, size_t offset, const char *fmt, ...)`
  - `size_t faBuildDiscoveryConfig(const FaMqttEntity *entity, const char *uniqueId, char *out, size_t size, const char *prefix = "floodalert")`
Use `FA_*` constants only; device class `moisture`/`power`/`energy` as appropriate, manufacturer `FLOODALERT`, model `FLOODALERT Water Level Alarm`. No `delay()` and no Arduino types.

- [ ] **Step 5: Run tests to confirm GREEN**

Run `pio test -d tests/native -e native`. Expected: all 11 named tests PASS.

- [ ] **Step 6: Commit**

`git add firmware/FLOODALERT/logic.h tests/native && git commit -m "feat: add pure FLOODALERT decision logic with native tests"`

---

### Task 3: Firmware core — sensors, LCD, INA219, dashboard, auth, NVS

**Files:**
- Create: `firmware/FLOODALERT/FLOODALERT.ino`, `firmware/FLOODALERT/secrets.example.h`, `firmware/FLOODALERT/sketch.yaml`, `firmware/FLOODALERT/platformio.ini`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino` again in Task 4

**Interfaces:**
- Consumes: `firmware/FLOODALERT/logic.h` from Task 2; `FLOODALERT_OTA_PASS` / `FLOODALERT_ENABLE_MQTT` are reserved macros but not implemented here.
- Produces: `buildStatusJson(char*, size_t)` reused by Task 4 for HTTP/MQTT; `INDEX_HTML` PROGMEM literal; endpoints `GET /`, `/api/status`, `/api/config`, `/api/override?mode=auto|silent|test`; cookie `floodalert_auth`; NVS keys from Global Constraints.

- [ ] **Step 1: Write `platformio.ini` with all four envs**

`[platformio] src_dir = .`; `[env]` with `platform = espressif32@8.0.0`, `board = esp32dev`, `framework = arduino`, `monitor_speed = 115200`, `upload_speed = 921600`; `lib_deps` SSD1306 is NOT used — depend only on `adafruit/Adafruit GFX Library@1.13.0`, `olikraus/U8g2@2.35.17` if needed for LCD, `adafruit/INA219@1.2.3`, `knolleary/PubSubClient@2.8`, `arduino-libraries/WiFi` from core. Four envs `esp32dev`, `esp32dev-mqtt` (`-DFLOODALERT_ENABLE_MQTT -DFLOODALERT_BROKER='"192.0.2.10"'`), `esp32dev-ota` (`-DFLOODALERT_OTA_PASS='"ci-ota-password"'`), `esp32dev-mqtt-ota` (both). Note: verify actual LCD library availability at compile time; if U8g2 pins conflict, use LiquidCrystal_I2C 1.1.4 instead and record the choice in README.

- [ ] **Step 2: Write `secrets.example.h` and `sketch.yaml`**

`secrets.example.h` declares `FLOODALERT_SSID`, `FLOODALERT_PASS`, optional `FLOODALERT_TOKEN`, optional `FLOODALERT_OTA_PASS` as commented `#define` templates only — no real credentials. `sketch.yaml` defines profile `floodalert` with the same deps, no `default_profile` key so arduino-cli `--fqbn` keeps working.

- [ ] **Step 3: Write the `.ino` core**

Use `faMedian5()` on five ADC samples, `faApplySensorPolarity()` with a compile-time `FLOODALERT_SENSOR_INVERT` flag (default false), `faWetDecision()` with NVS-persisted `sensor_on`/`sensor_off` and example defaults labelled as examples. Sample every 500 ms with `millis()`, no `delay()` in `loop()`. Drive GPIO26 red / GPIO27 green / GPIO25 buzzer via `faBuzzerLevel` logic in the sketch (alarm implies buzzer on; `silent` mode mutes buzzer but keeps LEDs and LCD), verify active-HIGH/LOW at hardware gate. On boot: scan I²C, require LCD at 0x27 or 0x3F (otherwise set `lcd=false` in status and Serial warning), probe INA219 at 0x40 with `setCalibration_32V_2A()`; integrate energy with `faEnergyIncrementWh()` every second. AP fallback `FLOODALERT-XXXX` after 20 s STA failure; mDNS `floodalert.local`.

- [ ] **Step 4: Add dashboard + auth**

Define `INDEX_HTML` as a `PROGMEM` raw literal ≤8192 B, Indonesian copy, no CDN, dark theme, 1 s polling of `/api/status`, mode buttons posting to `/api/override?mode=...`, and token enrolment via `?t=<token>` setting HttpOnly SameSite=Strict cookie `floodalert_auth`. Token from `FLOODALERT_TOKEN` if defined, else 12 hex digits from `ESP.getEfuseMac()` via `faFormatMacToken()`, printed to Serial with the enrol URL. `buildStatusJson(char*, size_t)` emits exactly the 22 keys from Global Constraints and is shared with MQTT later. `/api/status` and `/api/history` are public; `/api/config` (query args `delay_s`, `sensor_on`, `sensor_off`, `mode`) and `/api/override` require valid cookie and rate-limit 300 ms, with validation before the rate gate. Serve CSP with `default-src 'none'` + `'unsafe-inline'` and `X-Content-Type-Options: nosniff`. CI guard checks the literal (first PROGMEM raw literal must be `INDEX_HTML`).

- [ ] **Step 5: Verify base build**

Run `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` then `pio run -d firmware/FLOODALERT`. Expected: both PASS; flash ≤90%; record actual byte counts. If the LCD library cannot be installed, switch to the verified alternative from Step 1 and document it, do not remove LCD support.

- [ ] **Step 6: Commit**

`git add firmware/FLOODALERT && git commit -m "feat: port FLOODALERT firmware core with LCD, INA219 and token auth"`

---

### Task 4: Opt-in OTA, MQTT/HA discovery, history/export/chart

**Files:**
- Create: `firmware/FLOODALERT/mqtt.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino`

**Interfaces:**
- Consumes: `buildStatusJson(char*, size_t)` and 22-key status payload from Task 3; `faMqtt*()` helpers from Task 2.
- Produces: `CHART_HTML` PROGMEM literal ≤4096 B; `GET /api/history`, `GET /api/export`, `GET /chart`; 9 retained HA discovery configs; OTA gated by `FLOODALERT_OTA_PASS`.

- [ ] **Step 1: Write `mqtt.h` gated by `FLOODALERT_ENABLE_MQTT`**

Without the macro the file emits no code. With it: PubSubClient with 1536-byte buffer and 2 s TCP timeout; LWT installed inside `connect()` before the CONNECT packet; unique id from MAC suffix via `faMqttDeviceId()`; nine entities from `faMqttEntities()` with retained discovery configs built by `faBuildDiscoveryConfig()`; reconnect backoff via `faMqttShouldAttempt()` / `faMqttNextBackoffMs()`; `mqttLoop()` called from `loop()` after `server.handleClient()` so HTTP never blocks. Never reuse `FLOODALERT_TOKEN` as MQTT credential.

- [ ] **Step 2: Add OTA gate**

Compile ArduinoOTA only when `FLOODALERT_OTA_PASS` is defined with ≥8 chars; listen on `floodalert.local:8266`; `ArduinoOTA.handle()` guarded by `g_otaEnabled`. Without a valid password, print a Serial message and keep OTA disabled. Re-register mDNS on AP/STA transitions.

- [ ] **Step 3: Add history, export, and chart**

`HistSample { unsigned long t_s; float mw; bool wet; }` ring of 60 entries sampled once per second; `GET /api/history` returns JSON with `snprintf` bounds checks; `GET /api/export` returns CSV `t_s,mw,wet` with a reserved buffer; `GET /chart` serves `CHART_HTML` placed after `INDEX_HTML` so CI's first-literal regex still finds the dashboard. Chart shows raw sensor, wet/alarm state, power and energy with Indonesian labels and no CDN; all responses carry CSP, nosniff and no-store. `/chart` and both read endpoints stay public.

- [ ] **Step 4: Verify all four envs sequentially**

Run `pio run -d firmware/FLOODALERT -e esp32dev`, then `-e esp32dev-mqtt`, `-e esp32dev-ota`, `-e esp32dev-mqtt-ota`, one at a time. Expected: all PASS, flash ≤90%, `INDEX_HTML` ≤8192 B, `CHART_HTML` ≤4096 B. Record exact numbers for docs.

- [ ] **Step 5: Commit**

`git add firmware/FLOODALERT && git commit -m "feat: add opt-in OTA, MQTT discovery and history chart"`

---

### Task 5: Repo tests and CI enforcement

**Files:**
- Create: `tests/repo/firmware.test.js`, `tests/repo/mqtt.test.js`, `tests/repo/hygiene.test.js`, `tests/repo/proposal.test.js`
- Modify: `.github/workflows/ci.yml`

**Interfaces:**
- Consumes: source files from Tasks 1–4.
- Produces: `node --test tests/repo/*.test.js` passing; CI jobs that reproduce every local verification command.

- [ ] **Step 1: Write `firmware.test.js`**

Assert: pin assignments `GPIO34/26/27/25/21/22`; the exact 22 status keys; NVS keys `e_wh`, `sensor_on`, `sensor_off`, `delay_s`, `mode`; `INDEX_HTML` ≤8192 B and `CHART_HTML` ≤4096 B measured from the raw literals; no `delay(` inside `loop()`; `setCalibration_32V_2A` present; graceful path when INA219 absent; `FLOODALERT_SENSOR_INVERT` present; cookie name `floodalert_auth`; 300 ms rate gate before state-changing responses.

- [ ] **Step 2: Write `mqtt.test.js`**

Assert: gating on `FLOODALERT_ENABLE_MQTT`; 1536-byte buffer; 2 s timeout; LWT installed inside `connect()` before CONNECT; exactly 9 entity IDs from Global Constraints; `floodalert` prefix (never `smartlux`); four envs in `platformio.ini` and 90% flash ceiling; broker `192.0.2.10` for compile-only checks.

- [ ] **Step 3: Write `hygiene.test.js`**

Walk the whole repo except `.git/` and the SMARTLUX reference path; reject `LDR`, `PIR`, `MOSFET`, `OLED`, `BH1750`, `SLX_`, `smartlux` and `batasAir = 1500` in FLOODALERT-owned files. Assert `AGENTS.md` mentions the LCD photo gate, the ≤3.6 V pull-up rule, one 5 V source, and `/build-floodalert`; assert `docs/QUALITY-BAR.md` lists all six verification commands.

- [ ] **Step 4: Write `proposal.test.js`**

Assert BAB I–V headings, escaped logo placeholder, `[Isi]`, RAB `Rp193.000`/`Rp228.000`, INA219 row, no `†L`, no CJK characters, no line >10000 chars.

- [ ] **Step 5: Extend `ci.yml`**

Keep `proposal-guard`; add `arduino-build` (`arduino-cli compile` with `esp32:esp32:esp32`), `platformio-matrix` (four envs, sequential steps to avoid build-dir races, 90% flash check), `native-tests`, and `repo-tests`; all jobs use `permissions: contents: read`, checkout@v7, cache keyed on `platformio.ini`. Add a `build-floodalert` smoke step that prints `AGENTS.md` and runs the guard.

- [ ] **Step 6: Verify**

Run `node --test tests/repo/*.test.js` (expect all pass) and the local proposal guard (expect PASS).

- [ ] **Step 7: Commit**

`git add tests/repo .github/workflows/ci.yml && git commit -m "ci: enforce FLOODALERT parity and reject SMARTLUX leftovers"`

---

### Task 6: Parametric enclosure

**Files:**
- Create: `hardware/enclosure/floodalert_case.scad`, `hardware/enclosure/params.csv`, `hardware/enclosure/README.md`

**Interfaces:**
- Consumes: pin map and component list from Task 3.
- Produces: printable parametric case plus a measurement checklist; no binary STL.

- [ ] **Step 1: Write `floodalert_case.scad`**

Parameters at top for water container (transparent box), electronics box, LCD 16×2 opening, LED/buzzer holes, sensor cable gland, USB and DC jack cutouts, board standoffs and vents. Generate `case()` and `lid()` modules; render both by default. No SMARTLUX OLED/PIR/LDR cutouts.

- [ ] **Step 2: Write `params.csv` and `README.md`**

`params.csv`: parameter, nominal value, measured value, note rows for the group to fill. `README.md` in Indonesian: printing orientation, tolerances, which dimensions must be measured on the real ESP32/LCD/wadah, and a note that STL is intentionally not committed.

- [ ] **Step 3: Verify**

`grep -c 'module case\\|module lid' hardware/enclosure/floodalert_case.scad` returns 2; `grep -i 'oled\\|pir\\|ldr' hardware/enclosure/*` returns nothing; `git status --short` shows no `*.stl`.

- [ ] **Step 4: Commit**

`git add hardware/enclosure && git commit -m "feat: add parametric FLOODALERT enclosure"`

---

### Task 7: Documentation and proposal sync, then full verification

**Files:**
- Modify: `README.md`, `CHANGELOG.md`, `docs/calibration.md`, `.github/SECURITY.md`, `proposal_FLOODALERT_Kelompok_2.md`

**Interfaces:**
- Consumes: exact compile/test numbers from Tasks 3–5; INA219 decision from the spec; enclosure from Task 6.
- Produces: docs that match the code; final verification evidence.

- [ ] **Step 1: Sync the proposal**

Add INA219 to §2.7 component table, §3.3 diagram, §3.4 pin table (VIN+/VIN− on 5 V, SDA/SCL shared with LCD), §3.6 assembly, §3.7-F measurement procedure, §3.12 K3 (one source, USB disconnected during measurement), and Lampiran 3 V/I/P table. Keep BAB IV/V and one alarm level unchanged.

- [ ] **Step 2: Update `README.md` and `CHANGELOG.md`**

README: layout, toolchain commands, endpoint table, LCD/INA219 hardware gates, opt-in flags, known limits. CHANGELOG: new `[0.2.0] - 2026-11-27` with Added/Security/Changed entries, real compile sizes and test counts, with `[0.1.0]` preserved.

- [ ] **Step 3: Update `docs/calibration.md` and `.github/SECURITY.md`**

Calibration: INA219 zero/known-load check, threshold procedure with 10–20% hysteresis, LCD photo/level check, buzzer polarity, response time. SECURITY: token enrolment and cookie, opt-in OTA password separate from dashboard token, rate limit, trusted-LAN warning.

- [ ] **Step 4: Run full verification**

Run, in order: local proposal guard; `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`; four sequential `pio run -d firmware/FLOODALERT -e <env>`; `pio test -d tests/native -e native`; `node --test tests/repo/*.test.js`; `git status --short`; confirm the SMARTLUX repo has no new changes.

- [ ] **Step 5: Commit and report**

`git add README.md CHANGELOG.md docs/calibration.md .github/SECURITY.md proposal_FLOODALERT_Kelompok_2.md && git commit -m "docs: sync FLOODALERT proposal and docs with verified firmware"` then report exact compile/test numbers and the remaining physical hardware gates.

---

## Self-Review

- **Spec coverage:** every numbered port item in the spec maps to Tasks 1–7; all five builder-check fixes are in Task 1/5; the INA219 decision is pinned in Global Constraints, Task 1 Step 6, Task 3 Step 3, Task 5 Step 1, and Task 7 Step 1.
- **Step scan:** each step has one checkable deliverable; commands and expected outputs are explicit; no TBD placeholders.
- **Type consistency:** `fa*` signatures are defined in Task 2 and consumed by Tasks 3–5 with the same names; status key list is identical in Global Constraints, Task 3, and Task 5.
- **Review Focus:** each of the five inputs has an owning test in Task 2, Task 3, Task 5, or a documented hardware gate in Task 1.
- **Proportion:** the plan states decisions, contracts and tests rather than full program bodies; implementation code is not transcribed.
