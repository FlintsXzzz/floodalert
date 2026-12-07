// level_sampling.h - glue perangkat keras mode 4-level: peta pin dan pembacaan
// empat input digital. Logika murni tetap di logic4.h.
//
// Berkas ini di-include FLOODALERT.ino SETELAH global bersama (levelActive,
// levelStatus, levelWater, sensorFault, wet, alarmOn, redOn, greenOn, mode)
// dan LEVEL_DEBOUNCE_NEED terdeklarasi, karena sampleLevels() mengisi global
// tersebut. Tanpa FLOODALERT_MODE_4LEVEL berkas ini tidak menghasilkan kode.
//
// VERIFIKASI: polaritas, titik sadap, dan urutan wiring belum terukur. Status
// dan prosedur ukurnya ada di docs/calibration.md §7. Peta LEVEL_PINS di sini
// wajib sama dengan CHANNEL_GPIO di dashboard/src/domain/levels.ts; tes
// kontrak tests/repo menjaga kesamaan itu.
#pragma once

#if defined(FLOODALERT_MODE_4LEVEL)

#include "logic4.h"

// Peta pin level L1..L4. PIN_LEVEL_STROBE adalah GPIO kanal strobo yang
// diduga berkedip sendiri (VERIFIKASI §7.4); kanal itu memakai jendela
// pulsa, bukan debounce biasa.
// VERIFIKASI: urutan/warna kabel belum terukur (§7.1). Catatan warna lama
// (merah=GPIO33, kuning=GPIO35) bertentangan dengan tabel §7.1; jangan
// pilih salah satu sampai diukur.
static const int PIN_LEVEL1 = 32;  // L1
static const int PIN_LEVEL2 = 33;  // L2
static const int PIN_LEVEL3 = 34;  // L3 (ADC GPIO34 nonaktif di mode ini)
static const int PIN_LEVEL4 = 35;  // L4
static const int PIN_LEVEL_STROBE = PIN_LEVEL3;
static const int LEVEL_PINS[FA_LEVEL_COUNT] = {PIN_LEVEL1, PIN_LEVEL2, PIN_LEVEL3, PIN_LEVEL4};
// GPIO34 dipakai bersama: ADC satu-level dan L3 digital (mode eksklusif).
static_assert(PIN_LEVEL3 == PIN_SENSOR, "GPIO34 harus tetap pin L3/ADC");

static FaLevelRuntime levelRuntime;
static bool levelReady = false;
// Celah baru dilaporkan setelah bertahan melampaui jendela pulsa + debounce,
// sehingga surutnya air yang meninggalkan kanal pulsa ~1 s tidak dianggap
// fault. Fault statis tetap terdeteksi.
static const unsigned long LEVEL_FAULT_HOLD_MS =
    FA_PULSE_WINDOW_MS + LEVEL_DEBOUNCE_NEED * LEVEL_SAMPLE_MS;

// Empat input digital dibaca, difilter per kanal, lalu histeresis level
// menahan flap. LED level digerakkan transistor papan (ESP32 tidak drive):
// GPIO26/27 tidak disentuh di mode ini. Latch delay-off ADC tidak dipakai.
static void sampleLevels() {
  if (!levelReady) {
    int strobeIndex = -1;
    for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
      if (LEVEL_PINS[i] == PIN_LEVEL_STROBE) strobeIndex = i;
    }
    faLevelRuntimeInit(&levelRuntime, true, strobeIndex, FA_PULSE_WINDOW_MS,
                       LEVEL_DEBOUNCE_NEED);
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
