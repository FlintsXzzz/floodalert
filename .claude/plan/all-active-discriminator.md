# Plan: All-Active Discriminator — Board-Power Sense (Candidate A)

Status: APPROVED with ratchet amendment (user, Phase 3 gate). Implementation is
gated on the Section 7 measurement gate below. No discriminator constant ships
enabled before that gate passes.

Source: Backend workflow Phase 2 council synthesis (seats deepseek, mimo, glm;
beam failed) and Phase 3 planner blueprint, synthesized here. The ratchet
amendment restores the council resolution where the planner had rejected it.

## 1. Goal and hard invariants

Separate real L4 water (all four taps active) from a board-OFF indicator board
whose floating taps also read all-active. The discriminator label is the only
new output. Level reconstruction is untouched.

Invariants (review-blocking if violated):

- `sensorFault = faLevelSensorFault(levelActive, boardOn, LEVEL_PULLS_VERIFIED)`
  is the only fault assignment in 4-level sampling.
- `faLevelFault` is unchanged. All-active remains `false` there (locked by
  `tests/native/test/test_logic4/test_logic4.cpp`).
- Nothing lowers `levelWater`, changes `levelStatus` downward, or clears
  `alarmOn` because of the discriminator. Fault never suppresses alarm.
- No claim of verified dry/NORMAL from untrusted taps. While the board is
  proven OFF, the reported level is held (ratchet, section 5) and
  `sensor_fault` is true.
- No new `/api/status` key in v1. The 35-key contract stands. `sensor_fault`
  broadens semantically to: gap fault OR board proven OFF OR all-active with
  pulls not yet verified.
- No LCD state-machine change in v1. The alarm screen already shows
  `FAULT: CEK ELEKTRODA` when `sensorFault` is set during alarm.
- Default 1-level build behaviour is unchanged. All new code sits inside
  `#if defined(FLOODALERT_MODE_4LEVEL)`.

## 2. Phase 0 — Measurement gate (no enabling code before this passes)

Record everything in a new `docs/calibration.md` section 7.5. Until section 7.5
is complete, status stays PENDING and `LEVEL_PULLS_VERIFIED` stays `false`.

1. **7.1 COM destination.** Continuity trace of COM (brown): GND, board rail,
   transistor common, or floating. Photograph both board sides.
2. **Switch topology.** Which node the rocker interrupts (supply feed, ground
   return, SPDT to GND). A sense tap point must exist downstream of the switch.
   Continuity switch ON vs OFF.
3. **Polarity and tap voltages (7.2/7.3).** Per channel: collector and GPIO-pin
   voltage vs GND, dry and wet. Measured transistor supply. `invert` per
   channel against the current assumed `invert=true`. Gate: every GPIO32-35
   voltage <= 3.3 V dry and wet; fit a divider first if exceeded (never rely
   on the pin clamp).
4. **Existing pulls.** Inventory per tap (value + net), especially GPIO34/35
   (input-only, no internal pull).
5. **Board-OFF baseline.** Switch OFF, ESP32 connected: all four tap voltages
   and logic states, instantaneous and after the pulse window.
6. **COM-bonding stop test.** With board OFF, bond COM to ESP32 GND through a
   test lead (power-off continuity first, current-limited supply) and
   re-observe. **STOP / re-evaluate:** if bonding COM alone makes board-OFF
   taps read inactive, the missing common reference explains the symptom. Fix
   topology first and re-run 3-5. Do not build the discriminator on a wiring
   bug.
7. **Tap pulls.** Direction from measured polarity: active-LOW -> 10 kohm
   pull-up to ESP32 3V3 per tap; active-HIGH -> pull-down to GND. Placement on
   the ESP32 side of the connector so pulls stay live when the board is off.
   Re-measure board-OFF taps. Decision point: if pulls alone pass every
   acceptance-matrix cell, the sense wire becomes optional defence-in-depth
   and needs an explicit user decision before hardware is added.
8. **Sense-node voltages.** With the final network fitted, at the future GPIO
   pin: `V_on` (board ON), `V_off` (board OFF), broken-wire voltage, and
   backfeed rail voltage with board OFF. Pass criteria: `2.7 V <= V_on <=
   3.3 V`, `V_off <= 0.6 V`, broken wire >= 2.7 V (reads ON), backfeed rail
   <= 0.6 V with LEDs/buzzer unchanged from disconnected baseline. One
   resistor iteration allowed; do not loosen thresholds to fit.
9. **Switch bounce.** Toggle repeatedly; bounce must be shorter than the
   150 ms debounce window (3 samples at 50 ms).
10. **Spare GPIO unwired check.** Power-off continuity from the chosen header
    pin to every board net except the intended sense wire must be open.

Bench safety: continuity and pull-resistance measurements power-off only;
disconnect-first and current-limited supply before unknown taps touch a GPIO;
single regulated 5 V source; every voltage against the common GND.

Acceptance matrix (record in 7.5): board ON/OFF x dry / L1 / L1+L2 /
L1..L3 / L1..L4 wet x sense intact/disconnected. Record per cell: sense-pin
voltage and logic, L1-L4 tap logic, `water_level`, `sensor_fault`. Pass =
level/alarm never decreases because of sense state.

## 3. PIN_BOARD_ON selection

Rejected: GPIO25/26/27 (locked 1-level semantics, mode-reuse confusion, board
transducer adjacency), GPIO32-35 and 21/22 (in use), GPIO0/2/12/15 (strapping),
GPIO6-11 (SPI flash). GPIO36/39 are last resort only (input-only, no pulls).

Default candidate: **GPIO13**, fallbacks GPIO19 -> GPIO23 -> GPIO14. A
candidate is accepted only if: not in the rejected set; present on the exact
DevKit revision in hand; proven unwired by the gate-10 continuity check; and
meets the section 8 voltage criteria with the section 4 network. Record the
chosen pin, board revision, and continuity evidence in 7.5 before the
constant is written.

Constant location: `firmware/FLOODALERT/level_sampling.h` immediately after
`LEVEL_PINS`, inside the existing 4-level block. Compile-time constant, not
an NVS key (hardware truth must not persist silently across board swaps).

## 4. Sense topology (fail-safe)

Divider at the board end from the switched rail; weak pull-up at the ESP32
end; series protection resistor.

```
Board switched rail -- R_top --●-- sense wire -- R_prot (1k) -- GPIO (PIN_BOARD_ON)
                               |        (board end)
                             R_bot
                               |
                            Board GND
ESP32 end: GPIO -- R_pu (100k, external) -- ESP32 3V3   (no ESP-side divider)
```

Constraints: pin <= 3.3 V in every state (ON, OFF, broken, shorted to its own
GND); `2.7 V <= V_on <= 3.3 V`; `V_off <= 0.6 V` must beat the 100k pull-up
(R_bot path much stronger than R_pu when OFF); broken wire reads ~3.3 V = ON =
today's behaviour (hard requirement, never a manufactured dry reading);
backfeed into the OFF board is tens of uA and must not light LEDs or raise the
rail. If the measured rail is already <= 3.3 V, R_top may be a jumper.
`pinMode(PIN_BOARD_ON, INPUT)` only, never `INPUT_PULLUP` (the external
pull-up makes the broken-wire voltage determinate). Common ground is a
precondition; without it, use optoisolation instead and record that in 7.5.

## 5. Pure logic — `firmware/FLOODALERT/logic4.h`

Insert after `faLevelFault`. `faLevelFault` body must show zero changed lines.

```c
// Semua kanal aktif: pola ambang L4 nyata, BUKAN fault dengan sendirinya.
static inline bool faLevelAllActive(const bool active[4]);

// Tersangka sumber: catu papan terbaca OFF (sadapan tidak tepercaya), atau
// semua kanal aktif dengan pull terverifikasi belum ada. Hanya menambah
// flag fault; tidak pernah menurunkan level.
static inline bool faLevelSourceSuspect(const bool active[4], bool boardOn,
                                        bool pullsVerified);

// sensorFault 4-level: fault celah ATAU tersangka sumber.
static inline bool faLevelSensorFault(const bool active[4], bool boardOn,
                                      bool pullsVerified);

// Level air konservatif dari status: BAHAYA -> 4 (maksimum untuk status itu).
static inline int faWaterLevelFromStatus(int status);

// Ratchet: sampel tepercaya boleh menurunkan, sampel tidak tepercaya hanya
// boleh menahan atau menaikkan.
static inline int faLevelHeldStatus(int trustedStatus, int computedStatus,
                                    bool trusted);
```

Semantics:

- `faLevelSourceSuspect`: `!boardOn` -> true (any pattern). Else
  `faLevelAllActive(active) && !pullsVerified`.
- `faLevelSensorFault`: `faLevelFault(active) || faLevelSourceSuspect(...)`.
  `boardOn=true` never clears a gap fault.
- `faWaterLevelFromStatus`: NORMAL 0, WASPADA 1, SIAGA 2, BAHAYA 4, default 0.
- `faLevelHeldStatus`: trusted -> computed; untrusted ->
  `max(trustedStatus, computedStatus)`.

Truth table (native tests must cover):

| active | boardOn | pullsVerified | sensorFault | reported level |
|---|---|---|---|---|
| all-active | true | true | false (unless gap, impossible here) | computed (BAHAYA/4) |
| all-active | true | false | true | computed (BAHAYA/4, alarm on) |
| all-active | false | any | true | held: max(last trusted, BAHAYA) = BAHAYA/4 |
| none/prefix after trusted BAHAYA | false | any | true | held BAHAYA (never lowered) |
| none/prefix, boot, no trusted sample | false | any | true | computed (NORMAL/0) with fault set, never clean AMAN |
| gap pattern | any | any | true | held if untrusted, computed if trusted |

## 6. Glue — `firmware/FLOODALERT/level_sampling.h`

Constants after `LEVEL_PINS`:

```c
static const int PIN_BOARD_ON = 13; // VERIFIKASI: calibration 7.5 (pin kosong terukur)
static const bool LEVEL_PULLS_VERIFIED = false; // flip only with 7.5 complete
```

State after `levelReady`: `static FaDebouncer boardOnDeb;` and
`static int levelTrustedStatus = FA_NORMAL;`

Init inside the existing `!levelReady` block:
`faDebInit(&boardOnDeb, false, LEVEL_DEBOUNCE_NEED);`

Sample order inside `sampleLevels()`:

1. Existing init block.
2. Existing L1-L4 read/filter loop (unchanged).
3. Sense read: `const bool boardOn = faDebUpdate(&boardOnDeb, digitalRead(PIN_BOARD_ON) == HIGH);`
4. Existing hysteresis: `computedStatus = faLevelHystUpdate(...)` (keep the
   result in a local; hysteresis keeps tracking taps every sample).
5. Ratchet: `levelStatus = faLevelHeldStatus(levelTrustedStatus, computedStatus, boardOn);`
   then `if (boardOn) levelTrustedStatus = computedStatus;`
6. `levelWater`: trusted -> `faHighestWetElectrode(levelActive)`; untrusted ->
   `max(faHighestWetElectrode(levelActive), faWaterLevelFromStatus(levelStatus))`.
7. `sensorFault = faLevelSensorFault(levelActive, boardOn, LEVEL_PULLS_VERIFIED);`
8. Existing `wet` / `alarmOn` / `redOn` / `greenOn` lines unchanged, reading
   the held `levelStatus`. `boardOn` must not appear in those lines.

Note: with the sense hardware fitted (sequence section 9), board-OFF behaviour
changes from today by design (fault + held level). Board-ON behaviour is
identical to today except the all-active suspect clause while
`LEVEL_PULLS_VERIFIED` is false.

## 7. Sketch — `firmware/FLOODALERT/FLOODALERT.ino`

One functional change in the 4-level `setup()` block, after the `LEVEL_PINS`
loop: `pinMode(PIN_BOARD_ON, INPUT);` with a `// VERIFIKASI:` comment pointing
at calibration 7.5.

Explicitly unchanged: 1-level pin map, NVS keys, `buildStatusJson` (35 keys,
`sensor_fault` already emitted), LCD paths, `loop()` cadence (no `delay()`).

## 8. Tests

Native (`tests/native/test/test_logic4/test_logic4.cpp`), +3 functions:

1. `test_fa4_level_all_active` - nullptr false; exhaustive 16 masks, true iff
   mask == 0b1111.
2. `test_fa4_level_source_suspect` - full truth table over
   boardOn x pullsVerified x {all-active, none, prefix, gap}; plus
   `faWaterLevelFromStatus` mapping and `faLevelHeldStatus` cases (trusted
   lowers, untrusted holds/rises only).
3. `test_fa4_level_sensor_fault_combined` - exhaustive 16 masks x 2 x 2;
   expected = gap reference OR suspect semantics of section 5. Assert
   `faLevelFault(all) == false` still holds and boardOn never clears a gap.

Repo contract (`tests/repo/firmware.test.js`), +2 tests:

1. Sense pin/order/invariants: `PIN_BOARD_ON` present in
   `level_sampling.h`, value outside {21,22,25,26,27,32,33,34,35};
   `pinMode(PIN_BOARD_ON, INPUT);` in `setup()` after the level loop; no
   `INPUT_PULLUP` and no `digitalWrite(... PIN_BOARD_ON ...)`; the three new
   signatures exist in `logic4.h`; `faLevelFault` body contains no
   `boardOn`/`pullsVerified`; ordering inside `sampleLevels()`:
   `levelWater` assignment before `sensorFault =` assignment; `alarmOn` line
   contains no `boardOn`. Existing 35-key lock untouched.
2. Flip guard: expected value of `LEVEL_PULLS_VERIFIED` is derived from the
   7.5 completion sentinel (`Status: LENGKAP (<date>)` line present and no
   `[Isi]` after the 7.5 heading). The sentinel is added only in the flip
   commit (section 9), so the guard reads `false` until measurements are
   recorded. Never flip the constant alone.

Dashboard: no change in v1. `parseStatus` never reads `sensor_fault` and
re-raises level via `Math.max(reported, derived)`; firmware emits consistent
held `water_level` + raw `sensors.*`, so display stays conservative. A future
`board_on` key is a separate contract change (35 -> 36 keys, API-CONTRACT,
dashboard, MQTT), out of scope here.

Count cascade: +3 native (51 -> 54), +2 repo (110 -> 112 at plan time;
recount with the README commands, do not hardcode). Update `README.md` counts
in the same commit. Also fix the stale count sentence in
`docs/QUALITY-BAR.md` (40/93) in the same docs hunk.

## 9. Sequence and rollback

| Phase | Actions | Exit criterion | Rollback |
|---|---|---|---|
| 0 Measurement | Gate items 1-6, 10 (section 2). Docs only. | COM + switch topology known; no stop triggered, or topology fixed and re-measured | R0: nothing built |
| 1 Hardware install | Tap pulls (item 7), re-measure; sense divider/wire/pull-up; full acceptance matrix; fill 7.5 incl. chosen pin and resistor values. No sentinel yet (status: SIAP FLIP) | Section 8 criteria pass on the bench | R1: disconnect sense wire (reads ON = today's behaviour) and/or remove pulls |
| 2 Code, dormant | logic4 helpers, glue (constant false), ino pinMode, native + repo tests, count cascade. TDD order: native tests red, then code green | Repo suite + native green; 4-level builds green | R2: revert the phase commit |
| 3 Flip | One-line commit: `LEVEL_PULLS_VERIFIED` false -> true, plus 7.5 sentinel line. Re-run bench matrix on final firmware | Board-OFF all-active: fault true, level held, alarm on. Board-ON all-active: fault false. Broken wire: fault as board-ON | R3: flip the constant back (fastest), or disconnect the sense wire |
| 4 Verification | Six QUALITY-BAR commands plus both 4-level flag builds (below) | All green; hardware gate closed only with Phase 3 bench evidence | - |

Verification commands (from `docs/QUALITY-BAR.md`, envs sequential):

1. Proposal guard bash block from `.github/workflows/ci.yml`.
2. `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`
3. `pio run -d firmware/FLOODALERT -e esp32dev`, then `-mqtt`, `-ota`,
   `-mqtt-ota` (sequential, flash <= 90%).
4. `pio test -d tests/native -e native`
5. `node --test tests/repo/*.test.js`
6. Hardware gate: closed by Phase 1/3 measurement evidence, never by compile.

Plus: `PLATFORMIO_BUILD_FLAGS=-DFLOODALERT_MODE_4LEVEL pio run -d
firmware/FLOODALERT -e esp32dev` and the arduino-cli 4-level
`--build-property` compile.

## 10. Risks and accepted residuals

- COM bonding alone explains the symptom: stop at gate 6, fix topology first.
- Pulls alone fully fix board-OFF: sense wire becomes optional; explicit user
  decision at that point (plan default: keep pulls, skip sense wire and close
  the feature with measurements only).
- Board OFF + dry after pulls reads NORMAL with `sensor_fault=true` (ratchet
  holds only a previously trusted level; at boot nothing is trusted). It never
  shows clean AMAN because the fault flag and LCD fault line are set.
- Real water while board is OFF for maintenance: level holds last trusted;
  rising taps can only raise it. Display means "unverifiable, restore board
  power to measure" (note in 7.5).
- Dashboard cannot see the fault distinction in v1 (accepted; LCD + raw API
  show it). Future key is a separate contract change.
- Strobe premise (7.4.1) remains unmeasured independent debt. This feature
  does not close it.
- Sense-wire damage shorting a 5 V net to the pin: routing/insulation duty,
  recorded in 7.5 photos. Clamp diode out of v1 scope unless measurements
  show a credible 5 V exposure path.
- Switch bounce >= 150 ms: stop and redesign sense conditioning before code
  (no debounce constant change without measured justification).

## 11. Success criteria

- [ ] 7.5 filled from measurements, or an explicit gate-6 STOP with topology
  fix recorded.
- [ ] `faLevelFault` diff-empty; helpers exactly as section 5; single combined
  `sensorFault` assignment; `wet`/`alarmOn` lines unchanged.
- [ ] `LEVEL_PULLS_VERIFIED` flips only in the commit that adds the 7.5
  sentinel; repo guard derives its expectation from the sentinel.
- [ ] Native exhaustive tests green; repo locks green with 35 keys unchanged;
  README counts recount-matched.
- [ ] Six QUALITY-BAR commands plus both 4-level builds green, sequential.
- [ ] Bench matrix on flipped firmware attached to 7.5; hardware gate
  reported closed only on that evidence.
