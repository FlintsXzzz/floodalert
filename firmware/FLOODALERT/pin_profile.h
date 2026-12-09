// pin_profile.h - profil pin mode 4-level per papan. Murni: tanpa dependensi
// Arduino (hanya mewarisi <stdbool.h>/<stdint.h> lewat logic4.h).
//
// Profil dipilih saat build:
//   default (tanpa flag)      : L1..L4 = GPIO32/33/34/35, strobo di L3 (GPIO34)
//   -DFLOODALERT_PINS_MINIKIT : L1..L4 = GPIO25/18/27/32, strobo di L4 (GPIO32)
//
// Papan MiniKit (MH-ET LIVE V2.0, micro-USB) memakai pin VCC = 5 V dan
// mengekspos GPIO36/39 sebagai SVP/SVN (input-only), JTAG GPIO12-15, serta
// SD0-SD3/CLK/CMD sebagai pin flash.
//
// VERIFIKASI: titik sadap (anoda/katoda/kolektor), polaritas, dan tegangan
// kering/basah tiap jalur BELUM diukur. Nilai invert di bawah adalah asumsi
// aktif-LOW dari brief, bukan hasil pengukuran (docs/calibration.md §7).
#pragma once

#include "logic4.h"

#if defined(FLOODALERT_PINS_MINIKIT) && !defined(FLOODALERT_MODE_4LEVEL)
#error "FLOODALERT_PINS_MINIKIT hanya berlaku dengan FLOODALERT_MODE_4LEVEL"
#endif

enum FaPinProfile { FA_PINS_DEFAULT = 0, FA_PINS_MINIKIT = 1 };

#if defined(FLOODALERT_PINS_MINIKIT)
static const FaPinProfile FA_ACTIVE_PIN_PROFILE = FA_PINS_MINIKIT;
#else
static const FaPinProfile FA_ACTIVE_PIN_PROFILE = FA_PINS_DEFAULT;
#endif

// Pin L1..L4 per profil, urut dari elektroda terendah ke tertinggi.
static inline const int *faLevelPins(FaPinProfile profile) {
  static const int kDefault[FA_LEVEL_COUNT] = {32, 33, 34, 35};
  static const int kMinikit[FA_LEVEL_COUNT] = {25, 18, 27, 32};
  return profile == FA_PINS_MINIKIT ? kMinikit : kDefault;
}

// Indeks kanal strobo: default L3 (GPIO34), MiniKit L4 (GPIO32).
static inline int faLevelStrobeIndex(FaPinProfile profile) {
  return profile == FA_PINS_MINIKIT ? 3 : 2;
}

// Polaritas per jalur (true = aktif saat raw LOW).
// VERIFIKASI: ubah per jalur hanya dari hasil ukur §7.2-§7.3.
static inline bool faLevelInvert(FaPinProfile profile, int lane) {
  (void)profile;
  (void)lane;
  return true;
}

// Pin yang dilarang untuk sinyal: pin flash internal (6-11) dan strapping yang
// berisiko saat boot (0, 2, 5, 12, 15). Dipakai tes, bukan konfigurasi runtime.
static inline bool faPinForbiddenForSignal(int pin) {
  return (pin >= 6 && pin <= 11) || pin == 0 || pin == 2 || pin == 5 ||
         pin == 12 || pin == 15;
}
