// level_sampling.h - glue perangkat keras mode 4-level: peta pin (dari
// pin_profile.h) dan pembacaan empat input digital. Logika murni tetap di
// logic4.h.
//
// Berkas ini di-include FLOODALERT.ino SETELAH global bersama (levelActive,
// levelStatus, levelWater, sensorFault, wet, alarmOn, redOn, greenOn, mode),
// LEVEL_SAMPLE_MS, dan LEVEL_DEBOUNCE_NEED terdeklarasi, karena sampleLevels()
// mengisi global tersebut. Tanpa FLOODALERT_MODE_4LEVEL berkas ini tidak
// menghasilkan kode.
//
// VERIFIKASI: polaritas, titik sadap, dan urutan wiring belum terukur. Status
// dan prosedur ukurnya ada di docs/calibration.md §7. Peta pin per profil ada
// di pin_profile.h dan wajib sama dengan peta dashboard; tes kontrak
// tests/repo menjaga kesamaan itu.
#pragma once

#if defined(FLOODALERT_MODE_4LEVEL)

#include "logic4.h"
#include "pin_profile.h"

// Profil aktif: default (L1..L4 = GPIO32-35, strobo L3) atau MiniKit
// (-DFLOODALERT_PINS_MINIKIT: L1..L4 = GPIO25/18/27/32, strobo L4). Seluruh
// angka pin dan komentar VERIFIKASI tinggal di pin_profile.h.
static const FaPinProfile LEVEL_PROFILE = FA_ACTIVE_PIN_PROFILE;
static const int *const LEVEL_PINS = faLevelPins(LEVEL_PROFILE);
static const int LEVEL_STROBE_INDEX = faLevelStrobeIndex(LEVEL_PROFILE);

// GPIO34 dipakai bersama ADC satu-level dan L3 digital pada profil default.
#if !defined(FLOODALERT_PINS_MINIKIT)
static_assert(PIN_SENSOR == 34, "profil default memakai GPIO34 untuk L3/ADC");
#endif

static FaLevelRuntime levelRuntime;
static bool levelReady = false;
// Celah baru dilaporkan setelah bertahan melampaui jendela pulsa + debounce,
// sehingga surutnya air yang meninggalkan kanal pulsa ~1 s tidak dianggap
// fault. Fault statis tetap terdeteksi.
static const unsigned long LEVEL_FAULT_HOLD_MS =
    FA_PULSE_WINDOW_MS + LEVEL_DEBOUNCE_NEED * LEVEL_SAMPLE_MS;

// Empat input digital dibaca, difilter per kanal, lalu histeresis level
// menahan flap. LED level digerakkan transistor papan (ESP32 tidak drive):
// GPIO25/26/27 tidak disentuh sebagai output di mode ini. Latch delay-off ADC
// tidak dipakai.
static void sampleLevels() {
  if (!levelReady) {
    FaInputConfig cfg[FA_LEVEL_COUNT];
    for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
      cfg[i].invert = faLevelInvert(LEVEL_PROFILE, i);
    }
    faLevelRuntimeInit(&levelRuntime, cfg, LEVEL_STROBE_INDEX,
                       FA_PULSE_WINDOW_MS, LEVEL_DEBOUNCE_NEED);
    levelReady = true;
  }

  bool rawHigh[FA_LEVEL_COUNT];
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    rawHigh[i] = digitalRead(LEVEL_PINS[i]) == HIGH;
  }
  const FaLevelReading r = faLevelRuntimeUpdate(
      &levelRuntime, rawHigh, millis(), mode == FA_MODE_TEST, LEVEL_FAULT_HOLD_MS);
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) levelActive[i] = r.active[i];
  levelStatus = r.status;
  levelWater = r.water;
  sensorFault = r.fault;
  wet = r.wet;
  alarmOn = r.alarm;
  redOn = false;
  greenOn = false;
}

#endif  // FLOODALERT_MODE_4LEVEL
