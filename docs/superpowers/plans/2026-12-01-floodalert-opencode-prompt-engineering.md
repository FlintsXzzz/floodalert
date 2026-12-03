# Peningkatan Prompt OpenCode FLOODALERT Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Menerapkan peningkatan prompt OpenCode FLOODALERT minimal test-safe tanpa mengubah kontrak proyek.

**Architecture:** Pertahankan `AGENTS.md` sebagai aturan permanen dan `docs/QUALITY-BAR.md` sebagai definisi selesai; tambahkan perintah spesialis di `.opencode/command/`; jangan mengubah firmware atau tes.

**Tech Stack:** OpenCode V2 command markdown, Markdown Indonesia, test `node --test`, Arduino CLI, PlatformIO, proposal-guard shell dari CI.

**Spec:** `docs/superpowers/specs/2026-12-01-floodalert-opencode-prompt-engineering-design.md`

## Global Constraints

- Bahasa dokumentasi Indonesia; kode identifier tetap seperti adanya.
- Satu level peringatan saja: normal atau bahaya; tidak ada WARNING/DANGER tambahan.
- Histeresis `SENSOR_ON`/`SENSOR_OFF` 10–20% dari `SENSOR_ON`; nilai contoh bukan final; kalibrasi nyata.
- ESP32 DevKit GPIO34 sensor air ADC1 input-only ≤3,3 V; GPIO26 LED merah 220 Ω; GPIO27 LED hijau 220 Ω; GPIO25 buzzer; GPIO21/22 I²C; LCD 2004 20×4 I²C 0x27/0x3F.
- LCD wajib; verifikasi foto bagian belakang LCD; LCD paralel 16 pin gate stop; SDA/SCL ≤3,6 V; satu sumber 5 V teratur; tidak paralel keluaran konverter; tidak 5 V ke 3V3; tidak lebih dari satu jalur daya; tidak klaim pengukuran fisik tanpa bukti.
- LCD `FaLcdState`, `faLcdChooseState`, 20 karakter ASCII; prioritas `alarm air > sensor rusak > monitor > info > splash/boot`; LCD tidak memengaruhi alarm.
- `/api/status` tepat 20 kunci incl `sensor_fault`; pin map; NVS `sensor_on`, `sensor_off`, `delay_s`, `mode`; `loop()` tanpa `delay()`; `ACTION_GATE_MS = 300UL`; dua `R"slx(...)"`; `INDEX_HTML` ≤8192 B literal pertama; `CHART_HTML` ≤4096 B; `function` di HTML/JS satu spasi; `logic.h` bebas Arduino.
- `/api/config` dan `/api/override` POST-only; Origin exact scheme+authority bila dikirim; `Origin ditolak`; gate 300 ms; mutasi aman.
- PlatformIO tepat empat env `esp32dev`, `esp32dev-mqtt`, `esp32dev-ota`, `esp32dev-mqtt-ota`; sequential; broker `192.0.2.10` contoh TEST-NET-1 dua kali; `p > 90.0`; `mqtt.h` utuh dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.
- MQTT `FLOODALERT_ENABLE_MQTT`; `FLOODALERT_BROKER`; discovery `homeassistant/<component>/<node>/<id>/config`; tepat 7 entitas; `"true"`/`"false"`; JSON tidak truncated; LWT sebelum CONNECT; broker tidak `GANTI_BROKER`.
- OTA `FLOODALERT_OTA_PASS` ≥8; tidak sama `FLOODALERT_TOKEN`; `floodalert.local:8266`; env `esp32dev-ota`, `esp32dev-mqtt-ota` CI public password jangan flash nyata; `FLOODALERT_SENSOR_INVERT`.
- `secrets.h` gitignore; salin `secrets.example.h`; tanpa secrets firmware build AP `FLOODALERT-XXXX`; jangan commit `secrets.h`, `.pio/`, artefak build.
- Jangan sentuh predecessor; jangan `batasAir = 1500` tanpa penanda; pin `[Isi]`, `[TEMPAT LOGO RESMI SEKOLAH]`; RAB `Rp168.000`/`Rp203.000`; format proposal; `docs/QUALITY-BAR.md` tidak diubah; sumber kebenaran `proposal_FLOODALERT_Kelompok_2.md`, `firmware/FLOODALERT/`, `tests/repo/*.test.js`, `docs/QUALITY-BAR.md`.
- Perintah wajib persis: `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`; `pio run -d firmware/FLOODALERT -e esp32dev`; `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`; `pio run -d firmware/FLOODALERT -e esp32dev-ota`; `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`; `pio test -d tests/native -e native`; `node --test tests/repo/*.test.js`. Tidak mengarang perintah verifikasi. Proposal guard blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`. PlatformIO env wajib sequential. Flash ≤90%.
- `docs/QUALITY-BAR.md` definisi selesai; hardware gate fisik tetap pending tanpa bukti.

## Review Focus

- Command markdown tidak boleh mengarang perintah verifikasi baru atau menambah source of truth duplikat.
- Full replacement AGENTS bahasa Inggris tidak boleh masuk karena mematahkan test hygiene.
- Prioritas LCD tidak boleh menulis `ready` padahal repo `info`.
- POST-only/Origin wording tidak boleh berubah menjadi GET mutasi atau Origin wildcard.
- Public CI OTA/MQTT password tidak boleh dianggap aman untuk flash perangkat nyata.
- Dokumentasi kalibrasi tidak boleh mengarang nilai `SENSOR_ON`, `SENSOR_OFF`, V/I/R/P, atau hardware evidence.

## File Structure

- Modify `AGENTS.md`: perkuat wording minimal, simpan kontrak test-locked.
- Modify `.opencode/command/build-floodalert.md`: command utama verification-first.
- Create `.opencode/command/audit.md`.
- Create `.opencode/command/fix.md`.
- Create `.opencode/command/calibrate.md`.
- Create `.opencode/command/lcd.md`.
- Create `.opencode/command/mqtt.md`.
- Verify no changes to `docs/QUALITY-BAR.md`, `firmware/`, `tests/`, CI, proposal.

---

### Task 1: Baseline verification

**Files:**
- Test: `tests/repo/*.test.js`

**Interfaces:**
- Consumes: current repo tree.
- Produces: baseline result before editing.

- [ ] **Step 1: Run repo contract tests before changes**

Run: `node --test tests/repo/*.test.js`
Expected: PASS baseline; jika baseline gagal, catat kegagalan yang sudah ada tanpa memperbaiki diam-diam di task ini.

### Task 2: Minimal AGENTS wording upgrade

**Files:**
- Modify: `AGENTS.md`
- Test: `tests/repo/hygiene.test.js`, `tests/repo/proposal.test.js`

**Interfaces:**
- Consumes: current `AGENTS.md`, `docs/QUALITY-BAR.md`, `tests/repo/hygiene.test.js`.
- Produces: `AGENTS.md` dengan test-locked strings tetap; verification-first; no hardware claims; POST-only/Origin accurate; priority LCD `info`.

- [ ] **Step 1: Capture required locked strings**

Search `AGENTS.md` for `20 kunci`, `7 entitas`, `sensor_on`, `sensor_off`, `delay_s`, `mode`, `foto bagian belakang LCD`, `3,6 V`, `satu sumber 5 V`, `/build-floodalert`, `[Isi]`, `[TEMPAT LOGO RESMI SEKOLAH]`.
Expected: all present before and after edit.

- [ ] **Step 2: Apply minimal wording patch**

Keep Indonesian, current structure, source-of-truth hierarchy, six commands, no invented commands, no firmware changes. Add concise verification-first wording and correct `/api/config` `/api/override` POST-only + Origin wording if not already exact. Do not change hardware facts.

- [ ] **Step 3: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 3: Replace thin build command with full workflow

**Files:**
- Modify: `.opencode/command/build-floodalert.md`
- Test: `node --test tests/repo/*.test.js`

**Interfaces:**
- Consumes: `AGENTS.md`, `docs/QUALITY-BAR.md`, optional `docs/lcd-ascii-ui.md`, `docs/calibration.md`.
- Produces: `/build-floodalert` command in Indonesian with mandatory reading order, execution protocol, output format, no hardware completion claims.

- [ ] **Step 1: Rewrite command markdown**

Keep valid OpenCode command frontmatter `description`. Body requires restate request, list affected contracts, minimal diff, implement, run six verification commands sequential, proposal-guard, no hardware gate completion. `.opencode` skipped by hygiene scanner but content still must not duplicate truth.

- [ ] **Step 2: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 4: Add specialized read-only audit command

**Files:**
- Create: `.opencode/command/audit.md`
- Test: `node --test tests/repo/*.test.js`

**Interfaces:**
- Consumes: `AGENTS.md`, `docs/QUALITY-BAR.md`, firmware, tests, docs.
- Produces: read-only `/audit` command; findings table severity Blocker/High/Medium/Low; file:line; remediation order; hardware pending.

- [ ] **Step 1: Create command markdown**

Audit correctness (sensor policy, hysteresis, fault, LCD priority), maintainability, security (Origin, auth, secrets, OTA, MQTT, CSRF), documentation drift, hardware gate status. No edits.

- [ ] **Step 2: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 5: Add targeted fix command

**Files:**
- Create: `.opencode/command/fix.md`
- Test: `node --test tests/repo/*.test.js`

**Interfaces:**
- Consumes: defect description or failing test, current contracts.
- Produces: `/fix` command; smallest surface; pure `logic.h` preference; test update if contract changes; verification; before/after; no new features.

- [ ] **Step 1: Create command markdown**

Process reproduce → root cause file+line → minimal fix → update test in same change if needed → full verification. No hardware completion claims.

- [ ] **Step 2: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 6: Add calibration command

**Files:**
- Create: `.opencode/command/calibrate.md`
- Test: `node --test tests/repo/*.test.js`

**Interfaces:**
- Consumes: `docs/calibration.md`, measured readings, existing NVS keys.
- Produces: `/calibrate` command; no invented thresholds; `SENSOR_ON`/`SENSOR_OFF`; hysteresis 10–20%; NVS `sensor_on`/`sensor_off`; real measurement evidence; hardware gate pending unless measured.

- [ ] **Step 1: Create command markdown**

Require calibration procedure from `docs/calibration.md`; no final threshold without measured data; no claim hardware gate complete; no changing firmware threshold defaults without explicit request and verification.

- [ ] **Step 2: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 7: Add LCD command

**Files:**
- Create: `.opencode/command/lcd.md`
- Test: `node --test tests/repo/*.test.js`, `tests/native`

**Interfaces:**
- Consumes: `docs/lcd-ascii-ui.md`, `logic.h` `FaLcdState`, `faLcdChooseState`, `faPadRow`.
- Produces: `/lcd` command; exact 20 ASCII rows; priority `alarm air > sensor rusak > monitor > info > splash/boot`; cache; native tests; no alarm influence.

- [ ] **Step 1: Create command markdown**

Require reading `docs/lcd-ascii-ui.md`, verify 20 columns + pure ASCII, add/update native tests, verify alarm preempts decorative screens. Use repo `info`, not `ready`.

- [ ] **Step 2: Run native tests and repo contract tests**

Run: `pio test -d tests/native -e native`
Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 8: Add MQTT command

**Files:**
- Create: `.opencode/command/mqtt.md`
- Test: `node --test tests/repo/*.test.js`

**Interfaces:**
- Consumes: `firmware/FLOODALERT/mqtt.h`, `platformio.ini`, `docs/QUALITY-BAR.md`.
- Produces: `/mqtt` command; compile-time opt-in; inside `#if defined(FLOODALERT_ENABLE_MQTT)`; exactly 7 entities; topic format; payload; LWT; sequential builds; no flash public CI env.

- [ ] **Step 1: Create command markdown**

Require `esp32dev-mqtt`, `esp32dev-mqtt-ota`, `esp32dev`, sequential; broker not placeholder; no truncated JSON; `FLOODALERT_BROKER`; `FLOODALERT_OTA_PASS` not same token; public CI env never flashed.

- [ ] **Step 2: Build MQTT envs sequentially**

Run: `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`
Run: `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`
Expected: PASS under 90%.

- [ ] **Step 3: Run repo contract tests**

Run: `node --test tests/repo/*.test.js`
Expected: PASS.

### Task 9: Full verification and scope check

**Files:**
- Test: `tests/repo/*.test.js`, `tests/native`, `docs/QUALITY-BAR.md`, `.github/workflows/ci.yml`

**Interfaces:**
- Consumes: modified `AGENTS.md`, `.opencode/command/`, unchanged firmware/tests/docs.
- Produces: final verification evidence; no hardware claims.

- [ ] **Step 1: Run six QUALITY-BAR commands in order**

Run Arduino compile, sequential four PlatformIO builds, native tests, repo tests.
Expected: PASS; flash ≤90%.

- [ ] **Step 2: Run proposal-guard block**

Run blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`.
Expected: PASS.

- [ ] **Step 3: Confirm scope**

Check no changes to `firmware/`, `tests/`, `docs/QUALITY-BAR.md`, CI, proposal, `secrets.h`, `.pio`; no invented verification commands; no hardware gate marked complete.
