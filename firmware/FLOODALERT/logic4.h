// logic4.h - pure, host-testable level logic for the 4-level digital FLOODALERT.
//
// Migrasi dari 1-level ADC (GPIO34) ke 4-level digital (saluran Level1..Level4).
// Header ini murni: tanpa dependensi Arduino, hanya <stdbool.h>/<stdint.h>/<stddef.h>.
//
// Aturan: satu tingkat peringatan aktif pada satu waktu. Tidak ada level WARNING
// atau DANGER tambahan; hanya NORMAL, WASPADA, SIAGA, BAHAYA.
//
// PENTING: polaritas input adalah PARAMETER (dari konfigurasi/ukuran nyata),
// BUKAN konstanta yang ditebak. `invert` mengaktifkan ketika raw == LOW.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Empat tingkat peringatan: NORMAL, WASPADA, SIAGA, BAHAYA.
enum FaLevel {
  FA_NORMAL = 0,
  FA_WASPADA = 1,
  FA_SIAGA = 2,
  FA_BAHAYA = 3,
  FA_LEVEL_COUNT = 4,
};

static_assert(FA_LEVEL_COUNT == 4, "logic4.h level codes must stay 0..3");

// Pola nada per tingkat: SIAGA 200 ms ON / 800 ms OFF (periode 1000 ms);
// BAHAYA 300 ms ON / 300 ms OFF (periode 600 ms).
static const unsigned long FA_BEEP_SIAGA_PERIOD_MS = 1000UL;
static const unsigned int FA_BEEP_SIAGA_ON_MS = 200U;
static const unsigned long FA_BEEP_BAHAYA_PERIOD_MS = 600UL;
static const unsigned int FA_BEEP_BAHAYA_ON_MS = 300U;

// Kunci tingkat untuk log/status; nilai tidak dikenal fall back ke "normal".
static inline const char *faLevelKey(int level) {
  switch (level) {
    case FA_NORMAL: return "normal";
    case FA_WASPADA: return "waspada";
    case FA_SIAGA: return "siaga";
    case FA_BAHAYA: return "bahaya";
  }
  return "normal";
}

// Konfigurasi input: invert=true berarti aktif ketika raw == LOW. Ini PARAMETER
// dari konfigurasi/ukuran nyata, bukan tebakan tentang modul hardware.
struct FaInputConfig {
  bool invert;
};

// Terapkan konfigurasi input; cfg == NULL berarti tidak ada invert.
static inline bool faInputActive(bool raw, const FaInputConfig *cfg) {
  if (cfg != nullptr && cfg->invert) return !raw;
  return raw;
}

// Debouncer: stabil hanya setelah `need` sampel berturut-turut sama.
struct FaDebouncer {
  bool stable;
  bool candidate;
  unsigned int seen;
  unsigned int need;
};

static inline void faDebInit(FaDebouncer *d, bool initial, unsigned int need) {
  d->stable = initial;
  d->candidate = initial;
  d->seen = 0;
  d->need = need;
}

static inline bool faDebUpdate(FaDebouncer *d, bool raw) {
  if (raw == d->candidate) {
    ++d->seen;
  } else {
    d->candidate = raw;
    d->seen = 1;
  }
  if (d->seen >= d->need) {
    d->stable = d->candidate;
  }
  return d->stable;
}

// Cari tingkat tertinggi yang aktif; indeks 3 = BAHAYA ... indeks 0 = NORMAL.
// Tidak ada saluran aktif -> NORMAL.
static inline int faHighestActiveLevel(const bool active[4]) {
  if (active == nullptr) return FA_NORMAL;
  for (int i = FA_LEVEL_COUNT - 1; i >= 0; --i) {
    if (active[i]) return i;
  }
  return FA_NORMAL;
}

// Histeresis tingkat: naik butuh `upNeed` poll stabil, turun butuh `downNeed` poll
// stabil. Tidak ada transisi yang dikonfirmasi sebelum jumlah sampel terpenuhi.
struct FaLevelHysteresis {
  int current;
  int candidate;
  unsigned int seen;
};

static inline void faLevelHystInit(FaLevelHysteresis *h, int initial) {
  h->current = initial;
  h->candidate = initial;
  h->seen = 0;
}

static inline int faLevelHystUpdate(FaLevelHysteresis *h, int target, unsigned int upNeed, unsigned int downNeed) {
  if (target == h->current) {
    h->candidate = target;
    h->seen = 0;
    return h->current;
  }
  if (target == h->candidate) {
    ++h->seen;
  } else {
    h->candidate = target;
    h->seen = 1;
  }
  const bool rising = target > h->current;
  const unsigned int need = rising ? upNeed : downNeed;
  if (h->seen >= need) {
    h->current = h->candidate;
  }
  return h->current;
}

// Keluaran alarm: buzzer hanya menyala untuk SIAGA/BAHAYA; silent mematikan buzzer.
struct FaAlarmOutputs {
  int level;
  bool buzzer;
};

static inline FaAlarmOutputs faAlarmOutputs(int level, bool silent, unsigned long nowMs) {
  FaAlarmOutputs out;
  out.level = level;
  out.buzzer = false;
  if (!silent && level == FA_SIAGA) {
    out.buzzer = ((nowMs % FA_BEEP_SIAGA_PERIOD_MS) < (unsigned long)FA_BEEP_SIAGA_ON_MS);
  } else if (!silent && level == FA_BAHAYA) {
    out.buzzer = ((nowMs % FA_BEEP_BAHAYA_PERIOD_MS) < (unsigned long)FA_BEEP_BAHAYA_ON_MS);
  }
  return out;
}

// Debounce butuh 1..64 sampel stabil.
static inline bool faValidDebounceNeed(unsigned int need) {
  return need >= 1u && need <= 64u;
}

// Tingkat valid harus berada di rentang 0..3.
static inline bool faValidLevel(int level) {
  return level >= FA_NORMAL && level < FA_LEVEL_COUNT;
}
