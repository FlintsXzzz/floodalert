# Konsolidasi Mesin Status Implisit Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Kelompokkan keputusan transisi yang tersembunyi menjadi helper murni di `logic.h` tanpa mengubah perilaku, kontrak, atau keluaran.

**Architecture:** `logic.h` menyimpan state, event, transisi, dan `fa...StateKey()`; `FLOODALERT.ino` tetap pemegang `millis()`, I/O, NVS, WiFi, OTA, MQTT, dan aplikasi keluaran. `web_ui.h` tidak menyimpan state keputusan. Setiap task dibuat sendiri dan dapat diuji di host.

**Tech Stack:** C++ Arduino untuk ESP32; `logic.h` Arduino-free; Arduino CLI; PlatformIO; native tests; Node repo tests. Tidak ada dependensi baru.

**Spec:** `docs/superpowers/specs/2026-12-05-implicit-state-machines-design.md`

## Global Constraints

- Tidak ada perubahan perilaku, kontrak, atau keluaran. Safe refactor.
- Tidak ada level peringatan baru; hanya normal atau bahaya.
- Satu tempat untuk keputusan murni.
- `.ino` hanya glue I/O, waktu, NVS, WiFi, OTA, MQTT, dan penerapan output.
- `logic.h` harus bebas Arduino.
- Tidak ada kunci baru di `/api/status`; kontrak 20 kunci tetap.
- Tidak ada kunci NVS baru, POST/GET yang berubah, `Origin ditolak`, `ACTION_GATE_MS = 300UL`, atau `FA_MODE_COUNT`.
- Tidak ada tagline, helper text, atau secondary label baru; LCD 20 karakter ASCII per baris; alarm tidak boleh dipengaruhi LCD.
- `faSampleWindow`, ring riwayat, `ACTION_GATE_MS`, `faOutputPolicy`, `FaMode`, `FaLcdState`, `faLcdChooseState`, dan `BootPhase` tidak dipaksa menjadi mesin baru.
- Sensor fault tidak menyalakan alarm baru dan tidak menghapus alarm yang sudah aktif; merah hanya untuk alarm; sensor fault hanya menekan indikasi AMAN. Perilaku saturasi ADC saat ini dipertahankan.
- Waktu memakai unsigned subtraction rollover-safe. Tidak ada safe-state baru yang mengubah keluaran.
- `faOutputPolicy` tidak diubah. `faSensorValid` dan `faWetDecision` dipertahankan.
- PlatformIO env sequential; tidak ada dependensi baru.
- Semua string yang dijaga test tetap sama.
- UI/copy tetap terpisah dan hanya @designer; no tagline/helper/secondary labels.
- Verifikasi sebelum dan sesudah: enam perintah di `docs/QUALITY-BAR.md`; hardware gate hanya dengan bukti fisik nyata.

## Review Focus

- Sensor berada di rail (`0` atau `FA_ADC_MAX`): fault terlihat, tidak menyalakan alarm baru, tidak menghapus alarm, dan tidak menyalakan hijau; perilaku alarm dari `faWetDecision` tetap sama. Test harus mem-pin ini.
- Keluaran `wet` pada sensor invalid saat ini dihitung dari `faWetDecision`; tidak ada perubahan diam-diam. Test harus mem-pin ini.
- `millis()` rollover: `now - lastWetMs >= delayS * 1000UL` harus tetap unsigned; test boundary sebelum/sama/sesudah dan wrap. Tidak ada integer overflow baru.
- `delayS` valid 5..200; `mode` valid `FA_MODE_AUTO`, `FA_MODE_SILENT`, `FA_MODE_TEST`; `FA_MODE_TEST` mengaktifkan alarm meskipun tidak wet. `FA_MODE_SILENT` hanya membisu buzzer, tidak mematikan alarm. Test harus mem-pin ini.
- Urutan efek samping tetap: sensorFault -> wet -> lastWetMs -> alarmOn -> faOutputPolicy -> digitalWrite; tidak ada pemanggilan baru yang mengubah output lebih awal. Native test harus mem-pin ordering yang relevan.
- Network timeout `STA_TIMEOUT_MS=20000` dan `NET_CONNECTING -> NET_STA`, `NET_CONNECTING -> NET_AP`, `NET_STA/NET_AP` tidak berubah; `startAccessPoint` tetap melakukan efek samping di `.ino`. Test harus mem-pin ini.
- Persistensi: `persistState()` hanya menulis kunci yang berubah; `SAVE_MS=60000`; tidak ada NVS write di jalur kritis. Test harus mem-pin ini.
- Auth backoff tidak mengubah token, cookie, `Origin`, `Origin ditolak`, `publicReadsAllowed`, atau `authorized`. Test harus mem-pin ini.
- OTA/MQTT tidak menambah entitas dan tidak membocorkan password; AP password hanya Serial. Test harus mem-pin ini.
- `web_ui.h` tidak menyimpan state keputusan. UI copy tidak boleh mengubah visual tanpa @designer.

---

### Task 1: Baseline verification

**Files:**
- Modify: none

**Interfaces:**
- Consumes: repo commands di `docs/QUALITY-BAR.md`, `AGENTS.md`, `codemap.md`.
- Produces: bukti baseline sebelum edit.

- [ ] **Step 1: Baca peta dan kontrak** Baca `codemap.md`, `firmware/FLOODALERT/codemap.md`, `AGENTS.md`, `docs/QUALITY-BAR.md`, `firmware/FLOODALERT/FLOODALERT.ino`, `firmware/FLOODALERT/logic.h`, `tests/native/test/test_logic/test_logic.cpp`, `tests/repo/*.test.js`, `platformio.ini`, `web_ui.h`, `mqtt.h`. Tidak mengubah file.
- [ ] **Step 2: Run baseline repo tests** Run: `node --test tests/repo/*.test.js`. Expected: PASS (seluruh tes repo lolos; jumlah kasus dapat berubah, jangan kunci angka — pada 2026-12-05 terverifikasi 90 kasus).
- [ ] **Step 3: Run baseline native tests** Run: `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 4: Run baseline Arduino compile** Run: `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`. Expected: PASS.
- [ ] **Step 5: Run baseline PlatformIO envs sequentially** Run `pio run -d firmware/FLOODALERT -e esp32dev`, then `-e esp32dev-mqtt`, then `-e esp32dev-ota`, then `-e esp32dev-mqtt-ota`. Expected: PASS each; do not run in parallel.
- [ ] **Step 6: Run proposal-guard** Run blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`; isinya sama dengan `tests/repo/proposal.test.js`. Expected: PASS.
- [ ] **Step 7: Verify no edits** `git status --short`. Expected: only pre-existing changes plus this plan file; no firmware/test edits.

### Task 2: Gangguan sensor pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino:731-753`
- Test: `tests/native/test/test_logic/test_logic.cpp`

**Interfaces:**
- Consumes: `faSensorValid(int raw)`, `faClampAdc`, `FA_ADC_MAX`, `FA_SENSOR_RAIL_LSB`.
- Produces: `enum FaSensorState { FA_SENSOR_VALID, FA_SENSOR_FAULT };`, `FaSensorState faNextSensorState(FaSensorState current, int raw);`, `const char *faSensorStateKey(FaSensorState state);`.
- Consumes in `.ino`: `sensorFault` currently `bool`; map `true` -> `FA_SENSOR_FAULT`, `false` -> `FA_SENSOR_VALID`. Do not change `/api/status` keys or `sensor_fault` output.

- [ ] **Step 1: Write failing native test** Add test `faNextSensorState` valid->fault, fault->valid, rail `0`, rail `FA_ADC_MAX`, invalid negative/too-large clamped; `faSensorStateKey` returns `"valid"`/`"fault"`. Run `pio test -d tests/native -e native`. Expected: FAIL `faNextSensorState` not found.
- [ ] **Step 2: Implement pure transition** `FaSensorState faNextSensorState(FaSensorState current, int raw) { (void)current; return faSensorValid(raw) ? FA_SENSOR_VALID : FA_SENSOR_FAULT; }`. Preserve current no-memory semantics. Run test. Expected: PASS.
- [ ] **Step 3: Pin no alarm/output change** Test `faOutputPolicy` with `sensorFault=true/false`, `alarm` same, `mode` same, `wet` same; `red` same, `buzzer` same; `green=!wet&&!alarm&&!sensorFault`. Run test. Expected: PASS. `faOutputPolicy` is not modified.
- [ ] **Step 4: Wire `.ino`** Replace `sensorFault = !faSensorValid(raw);` with `sensorFault = faNextSensorState(sensorFault ? FA_SENSOR_FAULT : FA_SENSOR_VALID, raw) == FA_SENSOR_FAULT;`. Keep `wet`, `lastWetMs`, `alarmOn`, output order unchanged. Run `pio test -d tests/native -e native` and `node --test tests/repo/*.test.js`. Expected: PASS.
- [ ] **Step 5: Commit separately** `git add firmware/FLOODALERT/logic.h firmware/FLOODALERT/FLOODALERT.ino tests/native/test/test_logic/test_logic.cpp` and `git commit -m "refactor: pure sensor fault transition"`. No behavior change.

### Task 3: Alarm pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino:734-750`
- Test: `tests/native/test/test_logic/test_logic.cpp`

**Interfaces:**
- Consumes: `FaMode`, `FA_MODE_TEST`, `faOutputPolicy`, `faWetDecision`; current `alarmOn`, `lastWetMs`, `wet`, `mode`, `delayS`, `now`.
- Produces: `enum FaAlarmState { FA_ALARM_IDLE, FA_ALARM_ACTIVE, FA_ALARM_HOLD };`, `struct FaAlarmStateData { FaAlarmState state; unsigned long lastWetMs; };`, `FaAlarmStateData faNextAlarm(FaAlarmStateData current, bool wet, int mode, unsigned long delayS, unsigned long nowMs);`, `const char *faAlarmStateKey(FaAlarmState state);`.
- No `sensorFault` input is added; sensor fault does not clear alarm. No new output field.

- [ ] **Step 1: Write failing native test** Test idle+wet->active; idle+!wet->idle; active+!wet before timeout->hold; active+!wet at `now-lastWetMs >= delayS*1000`->idle; hold+wet->active; `FA_MODE_TEST`->active; `FA_MODE_SILENT` doesn't clear; rollover boundary. Run `pio test -d tests/native -e native`. Expected: FAIL `faNextAlarm` not found.
- [ ] **Step 2: Implement pure transition preserving order** `wet` updates before alarm; `if wet lastWetMs=now`; `mode==FA_MODE_TEST || wet -> active`; `else if active && now-lastWetMs >= delayS*1000 -> idle`. `FA_ALARM_HOLD` is a projection for display/log, not a separate output; preserve exactly current `alarmOn`. Run test. Expected: PASS.
- [ ] **Step 3: Pin safe state/no breaking** `faOutputPolicy` still `red=alarm`, `green=!wet&&!alarm&&!sensorFault`, `buzzer=alarm&&mode!=FA_MODE_SILENT`. No `faOutputPolicy` edit. Run `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 4: Wire `.ino`** Keep `wet = faWetDecision(...)`; call `faNextAlarm`; set `alarmOn = next.state != FA_ALARM_IDLE; lastWetMs=next.lastWetMs;`; call `faOutputPolicy(wet, alarmOn, mode, sensorFault)` unchanged; output order unchanged. Run repo + native tests. Expected: PASS.
- [ ] **Step 5: Commit separately** `git commit -m "refactor: pure alarm hold transition"`.

### Task 4: Network pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino:126-141`, `:703-716`, `:966-1039`
- Test: `tests/native/test/test_logic/test_logic.cpp`

**Interfaces:**
- Consumes: `NetState` currently in `.ino`; `STA_TIMEOUT_MS=20000`; `NET_CONNECTING`, `NET_STA`, `NET_AP`.
- Produces: `enum FaNetState { FA_NET_CONNECTING, FA_NET_STA, FA_NET_AP };`, `FaNetState faNextNetState(FaNetState current, bool connected, bool timedOut);`, `const char *faNetStateKey(FaNetState state);`. If retaining existing `NetState`, keep `netStateKey` output exactly `"connecting"`, `"sta"`, `"ap"`. No rename required.
- `.ino` remains responsible for `WiFi.mode`, `WiFi.begin`, `registerMdns`, `startAccessPoint`, `bootMs`, `Serial`. No AP password change.

- [ ] **Step 1: Write failing native test** `NET_CONNECTING + connected -> NET_STA`; `NET_CONNECTING + !connected + timedOut -> NET_AP`; `NET_CONNECTING + !connected + !timedOut -> NET_CONNECTING`; `NET_STA/NET_AP` unchanged; key strings. Run `pio test -d tests/native -e native`. Expected: FAIL.
- [ ] **Step 2: Implement pure transition** No hidden wait; `timedOut` computed by `.ino` with `now-bootMs>=STA_TIMEOUT_MS`. Run test. Expected: PASS.
- [ ] **Step 3: Wire `.ino`** Call pure helper inside `if (netState == NET_CONNECTING)`. Keep `registerMdns()` only on transition to `NET_STA`, `startAccessPoint()` only on timeout. Do not change `startAccessPoint` AP password logic. Run `node --test tests/repo/*.test.js` and `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 4: Commit** `git commit -m "refactor: pure network transition"`.

### Task 5: Persistensi pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino:401-...`, `:649`, `:672`, `:960-965`, `:1068-1070`
- Test: `tests/native/test/test_logic/test_logic.cpp`, `tests/repo/firmware.test.js`

**Interfaces:**
- Consumes: `persistedOn`, `persistedOff`, `persistedDelay`, `persistedMode`, `sensorOn`, `sensorOff`, `delayS`, `mode`, `SAVE_MS=60000`, NVS keys `sensor_on`, `sensor_off`, `delay_s`, `mode`.
- Produces: `enum FaPersistState { FA_PERSIST_CLEAN, FA_PERSIST_DIRTY, FA_PERSIST_SAVING };`, `struct FaPersistStateData { FaPersistState state; bool dirtyOn; bool dirtyOff; bool dirtyDelay; bool dirtyMode; unsigned long lastSavedMs; };`, `FaPersistStateData faNextPersist(FaPersistStateData current, bool onChanged, bool offChanged, bool delayChanged, bool modeChanged, unsigned long nowMs, unsigned long saveMs);`, `const char *faPersistStateKey(FaPersistState state);`. Names can be simplified only if consistent across tests.
- `.ino` remains responsible for `Preferences`, `persistState()`, NVS writes, `persisted*`, `lastSaveMs`. No NVS write in `faNextPersist`. No new NVS keys.

- [ ] **Step 1: Write failing native test** clean + no change -> clean; change -> dirty; periodic save when `now-lastSaved>=saveMs` -> saving; after save -> clean; no write while saving; no NVS key change; rollover. Run `pio test -d tests/native -e native`. Expected: FAIL.
- [ ] **Step 2: Implement pure transition** `faNextPersist` only computes `saveNeeded`; output `saveNeeded` if not already encoded in `FaPersistStateData`. Do not write. Run test. Expected: PASS.
- [ ] **Step 3: Wire `.ino`** `persistState()` still compares `sensorOn != persistedOn` etc and writes only changed keys; `lastSaveMs` still in `loop`. No NVS write inside time-critical `sampleSensor`. Run `node --test tests/repo/*.test.js`, `pio test -d tests/native -e native`, `node --test tests/repo/firmware.test.js`. Expected: PASS.
- [ ] **Step 4: Commit** `git commit -m "refactor: pure persistence transition"`.

### Task 6: Auth backoff pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino` auth slot region
- Test: `tests/native/test/test_logic/test_logic.cpp`, `tests/repo/behavioral.test.js`, `tests/repo/firmware.test.js`

**Interfaces:**
- Consumes: `AuthSlot { ip; failures; blockedUntilMs; }`, `authSlotFor`, `authAllowedNow`, `authNoteFailure`, `authNoteSuccess`, `authorized`, `originAllowed`, `publicReadsAllowed`, `faAuthBackoffMs`, `faValidConfiguredToken`, `faTokenEquals`, `faFindCookieValue`, `faOriginAllowed`.
- Produces: `enum FaAuthState { FA_AUTH_OPEN, FA_AUTH_BLOCKED };`, `FaAuthState faNextAuthState(FaAuthState current, bool authSuccess, unsigned long nowMs, unsigned long blockedUntilMs);`, `const char *faAuthStateKey(FaAuthState state);`. If existing `authAllowedNow`/`authNoteFailure`/`authNoteSuccess` suffice, no rename; add only `faAuthStateKey`.
- No token/cookie/Origin changes; `Origin ditolak` stays; `publicReadsAllowed` stays; no new `/api/status` keys.

- [ ] **Step 1: Write failing native test** open+failure->blocked; blocked+now<blockedUntil->blocked; blocked+now>=blockedUntil->open; success->open; rollover; no token mutation. Run `pio test -d tests/native -e native`. Expected: FAIL.
- [ ] **Step 2: Implement pure transition** Use unsigned subtraction rollover-safe. Run test. Expected: PASS.
- [ ] **Step 3: Wire `.ino`** Keep `sendAuthThrottled`, `authNoteFailure`, `authNoteSuccess`, `authorized`, `originAllowed`. Run `node --test tests/repo/*.test.js`, `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 4: Commit** `git commit -m "refactor: pure auth backoff transition"`.

### Task 7: OTA pure transition

**Files:**
- Modify: `firmware/FLOODALERT/logic.h`
- Modify: `firmware/FLOODALERT/FLOODALERT.ino` `otaSetup`, `otaHandle`
- Test: `tests/native/test/test_logic/test_logic.cpp`, `tests/repo/firmware.test.js`

**Interfaces:**
- Consumes: `otaEnabled`, `FLOODALERT_OTA_PASS`, `ArduinoOTA`, `faValidOtaPass`, port `8266`. Correction (2026-12-05): no `ArduinoOTA` callbacks are registered in current code or HEAD; the lifecycle is implicit via `begin()` in `otaSetup` and `handle()` in `otaHandle`. Decision (2026-12-05): B-lite — this task registers flag-only `onStart`/`onEnd`/`onError` callbacks; no `onProgress`.
- Produces: `enum FaOtaState { FA_OTA_DISABLED, FA_OTA_IDLE, FA_OTA_IN_PROGRESS, FA_OTA_ERROR };`, `FaOtaState faNextOtaState(FaOtaState current, bool enabled, bool startEvent, bool endEvent, bool errorEvent);`, `const char *faOtaStateKey(FaOtaState state);`. No `FA_OTA_START` state and no progress percent. No `FLOODALERT_ENABLE_OTA` macro added; no `secrets.h` committed.
- `.ino` remains responsible for `ArduinoOTA.setPort`, `setPassword`, `setSignature` (signed-OTA path is outside this task; do not change it), `begin`/`handle`, flag-only `onStart`/`onEnd`/`onError` callback registration (no `onProgress`; no Serial/delay/network inside callbacks), safe output state. No hidden wait.

- [ ] **Step 1: Write failing native test** B-lite transitions: `!enabled` -> disabled regardless of events; disabled+enabled -> idle; idle+startEvent -> in_progress; in_progress+endEvent -> idle; idle/in_progress+errorEvent -> error; error stays latched without events; error+startEvent -> in_progress; no START state and no progress percent; stable keys; no secret in key. Run `pio test -d tests/native -e native`. Expected: FAIL.
- [ ] **Step 2: Implement pure transition** Implement exactly the Step 1 table; events are consumed-once booleans supplied by `.ino`, the pure function does no I/O and clears nothing. Preserve `faValidOtaPass`; `FLOODALERT_OTA_PASS` min 12, >=3 classes, not repeated; not same as `FLOODALERT_TOKEN`; `FLOODALERT_OTA_PASS` absent `otaEnabled=false`. Run test. Expected: PASS.
- [ ] **Step 3: Wire `.ino`** Register flag-only `onStart`/`onEnd`/`onError` callbacks in `otaSetup` (set event flags only; no Serial/delay/network inside callbacks; no `onProgress`); in `otaHandle`, after `ArduinoOTA.handle()` returns, call `faNextOtaState` with the consumed flags and then clear them; signed-OTA path untouched; no output changes from this task. Host tests prove the pure transitions only — callback behavior on device is a hardware gate requiring one real OTA run; do not claim it verified without that run. Run `node --test tests/repo/*.test.js`, `pio test -d tests/native -e native`, Arduino + PlatformIO OTA env sequential. Expected: PASS.
- [ ] **Step 4: Commit** `git commit -m "refactor: pure OTA session transition"`.

### Task 8: MQTT pure transition

**Files:**
- Modify: `firmware/FLOODALERT/mqtt.h` only inside `#if defined(FLOODALERT_ENABLE_MQTT)`
- Modify: `firmware/FLOODALERT/logic.h`
- Test: `tests/repo/mqtt.test.js`, `tests/native/test/test_logic/test_logic.cpp`

**Interfaces:**
- Consumes: `mqttEnabled`, `faMqttConfigured`, `faMqttShouldAttempt`, `PubSubClient`, `mqttInit`, `mqttLoop`, `mqttDiscovery`, `FaMqttTopicKind`, `faMqttTopic`, Home Assistant discovery, `FLOODALERT_BROKER`, `FLOODALERT_ENABLE_MQTT`.
- Produces: `enum FaMqttState { FA_MQTT_OFF, FA_MQTT_BACKOFF, FA_MQTT_CONNECT, FA_MQTT_CONNECTED };`, `FaMqttState faNextMqttState(FaMqttState current, bool enabled, bool configured, bool connected, bool backoffElapsed);`, `const char *faMqttStateKey(FaMqttState state);`. No `faMqttShouldAttempt` replacement; no `FaMqttTopicKind` change; no `mqtt.h` edits outside `#if defined(FLOODALERT_ENABLE_MQTT)`.
- No MQTT entity added; no `/api/status` key; no broker change; no secret in key; no UI copy.

- [ ] **Step 1: Write failing test** off+!enabled->off; off+enabled+configured->connect; backoff+!elapsed->backoff; backoff+elapsed->connect; connect+connected->connected; connected+!connected->backoff; keys. Run `node --test tests/repo/mqtt.test.js` and `pio test -d tests/native -e native`. Expected: FAIL.
- [ ] **Step 2: Implement pure transition** Preserve `faMqttShouldAttempt` and `faMqttConfigured`. Run tests. Expected: PASS.
- [ ] **Step 3: Wire `mqtt.h`** Only inside `#if defined(FLOODALERT_ENABLE_MQTT)`. Run `pio run -d firmware/FLOODALERT -e esp32dev-mqtt` and `-e esp32dev-mqtt-ota` sequentially. Expected: PASS. `mqtt.h` intact outside macro.
- [ ] **Step 4: Commit** `git commit -m "refactor: pure MQTT session transition"`.

### Task 9: LCD/Boot preserved, no extraction

**Files:**
- Modify: `codemap.md`, `firmware/FLOODALERT/codemap.md`, `docs/superpowers/specs/2026-12-05-implicit-state-machines-design.md`

**Interfaces:**
- Consumes: `FaLcdState`, `faLcdChooseState`, `faLcdStateKey`, `faLcdArtRow`, `BootPhase`, `lcdBootMs`, `lcdCacheValid`, `LCD_ANIM_MS`, `LCD_REFRESH_MS`, `FA_LCD_*`.
- Produces: documentation only. No firmware behavior change. No UI copy change. No `FaLcdState` new state. No `BootPhase` new state. No `FaMode` new mode. No `/api/status` key.

- [ ] **Step 1: Verify no change needed** Confirm `faLcdChooseState` priority `alarm > sensor fault > monitor > info > splash/boot`; `FA_LCD_ALARM` first; `setupDone` from `BOOT_READY`; `samplesSeen` from `faSampleWindowReady`; no LCD effect on alarm; every LCD line exactly 20 ASCII. Run `node --test tests/repo/*.test.js`. Expected: PASS.
- [ ] **Step 2: Update codemap only** Document existing `FaLcdState` transition table and `BootPhase` without changing code. Run `node --test tests/repo/*.test.js`. Expected: PASS.
- [ ] **Step 3: Commit docs** `git commit -m "docs: map LCD and boot states"`. UI/copy remains @designer if any copy changes.

### Task 10: Observability key and codemap sync

**Files:**
- Modify: `codemap.md`, `firmware/FLOODALERT/codemap.md`
- Modify: `firmware/FLOODALERT/logic.h` only for `fa...StateKey` additions
- Modify: `docs/superpowers/specs/2026-12-05-implicit-state-machines-design.md`

**Interfaces:**
- Consumes: `netStateKey`, `bootPhaseKey`, `faLcdStateKey`, `faModeKeyFor`, `faSensorStateKey`, `faAlarmStateKey`, `faNetStateKey`, `faPersistStateKey`, `faAuthStateKey`, `faOtaStateKey`, `faMqttStateKey`.
- Produces: same `key` names as existing serial logs; no new `/api/status` keys; no secret in logs; no sensitive data in logs.

- [ ] **Step 1: Add key tests** `fa...StateKey` returns stable ASCII; unknown enum returns safe default; no `password`, `token`, `Origin`, AP pass. Run `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 2: Update codemap** Sync `codemap.md` and `firmware/FLOODALERT/codemap.md` with transition tables, preserved helpers, no new UI, no hardware claims. Run `node --test tests/repo/*.test.js`. Expected: PASS.
- [ ] **Step 3: Commit docs** `git commit -m "docs: sync state machine map"`.

### Task 11: Full verification and no-breaking check

**Files:**
- Modify: none after reconciling writer lanes.

**Interfaces:**
- Consumes: all changes; six commands di `docs/QUALITY-BAR.md`; proposal-guard; no hardware gate claim.

- [ ] **Step 1: Run fast tests** `node --test tests/repo/*.test.js`. Expected: PASS.
- [ ] **Step 2: Run native** `pio test -d tests/native -e native`. Expected: PASS.
- [ ] **Step 3: Run Arduino** `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`. Expected: PASS.
- [ ] **Step 4: Run PlatformIO sequential** `pio run -d firmware/FLOODALERT -e esp32dev`, `-e esp32dev-mqtt`, `-e esp32dev-ota`, `-e esp32dev-mqtt-ota`. Expected: PASS each; sequential.
- [ ] **Step 5: Run proposal-guard** blok `proposal-guard` di `.github/workflows/ci.yml`. Expected: PASS.
- [ ] **Step 6: Check diff** `git diff --check`, `git diff`, `git status`. Expected: no unrelated changes; no secrets; no `.pio`; no `secrets.h`; no artifacts; no `.stl`; no API/contract changes; no hardware claim.
- [ ] **Step 7: Hardware gate remains separate** Do not claim physical proof. Hardware gate in `docs/QUALITY-BAR.md` requires real measurement. Expected: software checks only; hardware not verified unless separate evidence exists.
