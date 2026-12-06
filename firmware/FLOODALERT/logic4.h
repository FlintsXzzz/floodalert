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
  if (d == nullptr) return;
  d->stable = initial;
  d->candidate = initial;
  d->seen = 0;
  d->need = need;
}

static inline bool faDebUpdate(FaDebouncer *d, bool raw) {
  if (d == nullptr) return false;
  // need == 0 berarti belum terinit (atau tidak valid): jangan pernah
  // mengonfirmasi kandidat atau mengubah state. Struct nol bersifat inert
  // sampai diinit lewat faDebInit dengan need >= 1.
  if (d->need == 0u) return d->stable;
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

// Jendela pulsa untuk sadapan yang berkedip sendiri (mis. LED strobo):
// setelah sampel aktif pertama, kanal dianggap aktif selama `windowMs`
// sejak sampel aktif terakhir. Selisih memakai pengurangan unsigned sehingga
// aman saat waktu bergulung (wrap millis()).
static const unsigned long FA_PULSE_WINDOW_MS = 1000UL;

struct FaPulseWindow {
  bool seen;
  unsigned long lastActiveMs;
  unsigned long windowMs;
};

static inline void faPulseInit(FaPulseWindow *w, unsigned long windowMs) {
  if (w == nullptr) return;
  w->seen = false;
  w->lastActiveMs = 0UL;
  w->windowMs = windowMs;
}

static inline bool faPulseUpdate(FaPulseWindow *w, bool active, unsigned long nowMs) {
  if (w == nullptr) return false;
  if (active) {
    w->seen = true;
    w->lastActiveMs = nowMs;
  }
  if (!w->seen) return false;
  return (nowMs - w->lastActiveMs) <= w->windowMs;  // unsigned, wrap-safe
}

// Filter satu kanal level: debounce sampel berturut-turut, atau jendela pulsa
// untuk kanal yang diduga berkedip sendiri. Jenis dipilih sekali saat init.
// Struct non-null wajib diinit lewat init-nya sebelum update pertama.
struct FaLevelFilter {
  bool usePulse;
  FaDebouncer deb;
  FaPulseWindow pulse;
};

static inline void faLevelFilterInitDebounced(FaLevelFilter *f, unsigned int need) {
  if (f == nullptr) return;
  f->usePulse = false;
  faDebInit(&f->deb, false, need);
  faPulseInit(&f->pulse, 0UL);  // payload nonaktif selalu terinit aman
}

static inline void faLevelFilterInitPulse(FaLevelFilter *f, unsigned long windowMs) {
  if (f == nullptr) return;
  f->usePulse = true;
  faPulseInit(&f->pulse, windowMs);
  faDebInit(&f->deb, false, 1);  // payload nonaktif selalu terinit aman
}

static inline bool faLevelFilterUpdate(FaLevelFilter *f, bool active, unsigned long nowMs) {
  if (f == nullptr) return false;
  if (f->usePulse) return faPulseUpdate(&f->pulse, active, nowMs);
  (void)nowMs;
  return faDebUpdate(&f->deb, active);
}

// Cari tingkat tertinggi yang aktif; indeks 3 = BAHAYA ... indeks 0 = NORMAL.
// Tidak ada saluran aktif -> NORMAL.
static inline int faHighestActiveLevel(const bool (*active)[FA_LEVEL_COUNT]) {
  if (active == nullptr) return FA_NORMAL;
  for (int i = FA_LEVEL_COUNT - 1; i >= 0; --i) {
    if ((*active)[i]) return i;
  }
  return FA_NORMAL;
}

// Elektroda basah tertinggi: 0 bila tidak ada (atau array null), sebaliknya
// indeks elektroda aktif + 1 (1..4). active[0]=L1 (terendah) ... active[3]=L4.
static inline int faHighestWetElectrode(const bool (*active)[FA_LEVEL_COUNT]) {
  if (active == nullptr) return 0;
  for (int i = FA_LEVEL_COUNT - 1; i >= 0; --i) {
    if ((*active)[i]) return i + 1;
  }
  return 0;
}

// Tingkat status dari jumlah elektroda basah: L1 -> WASPADA, L2 -> SIAGA,
// L3/L4 -> BAHAYA. Nilai di-clamp ke 0..3; array null -> NORMAL.
static inline int faStatusLevel(const bool (*active)[FA_LEVEL_COUNT]) {
  int level = faHighestWetElectrode(active);
  if (level < FA_NORMAL) level = FA_NORMAL;
  if (level > FA_BAHAYA) level = FA_BAHAYA;
  return level;
}

// Celah level: benar bila ada elektroda kering di bawah elektroda basah
// (basah di atas kering) -- pembacaan tidak konsisten. Array null -> salah.
static inline bool faLevelFault(const bool (*active)[FA_LEVEL_COUNT]) {
  if (active == nullptr) return false;
  bool sawDry = false;
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    if (!(*active)[i]) {
      sawDry = true;
    } else if (sawDry) {
      return true;
    }
  }
  return false;
}

// Nama tampilan tingkat (huruf besar); nilai tidak dikenal -> "NORMAL".
static inline const char *faLevelName(int level) {
  switch (level) {
    case FA_NORMAL: return "NORMAL";
    case FA_WASPADA: return "WASPADA";
    case FA_SIAGA: return "SIAGA";
    case FA_BAHAYA: return "BAHAYA";
  }
  return "NORMAL";
}

// Tingkat air untuk dashboard: 0 bila semua kering, sebaliknya indeks
// elektroda basah tertinggi + 1 (1..4). Array null -> 0.
static inline int faWaterLevelFromActive(const bool (*active)[FA_LEVEL_COUNT]) {
  return faHighestWetElectrode(active);
}

// Label tampilan untuk water_level 0..4; nilai di luar rentang -> "NORMAL".
// Level 3 = SIAGA TINGGI, level 4 = BAHAYA.
static inline const char *faWaterLevelLabel(int level) {
  switch (level) {
    case 0: return "NORMAL";
    case 1: return "WASPADA";
    case 2: return "SIAGA";
    case 3: return "SIAGA TINGGI";
    case 4: return "BAHAYA";
  }
  return "NORMAL";
}

// Bar empat segmen "[##--]" dengan ukuran penyangga eksplisit. Level di-clamp
// ke 0..4; penyangga < 7 byte diisi string kosong, null/ukuran 0 tanpa tulis.
static inline void faLevelBar(char *out, size_t outSize, int waterLevel) {
  if (out == nullptr || outSize == 0) return;
  if (outSize < 7) {
    out[0] = '\0';
    return;
  }
  int n = waterLevel;
  if (n < 0) n = 0;
  if (n > 4) n = 4;
  out[0] = '[';
  for (int i = 0; i < 4; ++i) {
    out[1 + i] = (i < n) ? '#' : '-';
  }
  out[5] = ']';
  out[6] = '\0';
}

// Histeresis tingkat: naik butuh `upNeed` poll stabil, turun butuh `downNeed` poll
// stabil. Tidak ada transisi yang dikonfirmasi sebelum jumlah sampel terpenuhi.
struct FaLevelHysteresis {
  int current;
  int candidate;
  unsigned int seen;
};

static inline void faLevelHystInit(FaLevelHysteresis *h, int initial) {
  if (h == nullptr) return;
  h->current = initial;
  h->candidate = initial;
  h->seen = 0;
}

static inline int faLevelHystUpdate(FaLevelHysteresis *h, int target, unsigned int upNeed, unsigned int downNeed) {
  if (h == nullptr) return FA_NORMAL;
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
