// level_sampling.h - glue perangkat keras mode 4-level: peta pin, filter per
// kanal, dan pembacaan empat input digital. Logika murni tetap di logic4.h.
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

// Satu kanal level: konfigurasi polaritas dan filternya. Pin dibaca langsung
// dari LEVEL_PINS[i] (satu sumber peta pin, tanpa salinan runtime). Jenis
// filter dipilih sekali dari PIN_LEVEL_STROBE saat init, bukan per sampel.
struct LevelChannel {
  FaInputConfig cfg;
  FaLevelFilter filter;
};

static LevelChannel levelChannels[FA_LEVEL_COUNT] = {
    {{true}, {}},
    {{true}, {}},
    {{true}, {}},
    {{true}, {}},
};
static FaLevelHysteresis levelHyst;
static bool levelReady = false;

// Empat input digital dibaca, difilter per kanal, lalu histeresis level
// menahan flap. LED level digerakkan transistor papan (ESP32 tidak drive):
// GPIO26/27 tidak disentuh di mode ini. Latch delay-off ADC tidak dipakai.
static void sampleLevels() {
  if (!levelReady) {
    for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
      LevelChannel &ch = levelChannels[i];
      if (LEVEL_PINS[i] == PIN_LEVEL_STROBE) {
        faLevelFilterInitPulse(&ch.filter, FA_PULSE_WINDOW_MS);
      } else {
        faLevelFilterInitDebounced(&ch.filter, LEVEL_DEBOUNCE_NEED);
      }
    }
    faLevelHystInit(&levelHyst, FA_NORMAL);
    levelReady = true;
  }

  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    const bool act = faInputActive(digitalRead(LEVEL_PINS[i]) == HIGH, &levelChannels[i].cfg);
    levelActive[i] = faLevelFilterUpdate(&levelChannels[i].filter, act, millis());
  }
  levelStatus = faLevelHystUpdate(&levelHyst, faStatusLevel(&levelActive), 1, 2);
  levelWater = faHighestWetElectrode(&levelActive);

  // Semua kanal aktif diperlakukan sebagai pola mencapai L4, bukan fault.
  // Jembatan ke variabel global yang dipakai status, LCD, dan MQTT ada di bawah.
  sensorFault = faLevelFault(&levelActive);
  wet = levelStatus != FA_NORMAL;
  alarmOn = (levelStatus == FA_BAHAYA) || mode == FA_MODE_TEST;
  redOn = false;
  greenOn = false;
  // GPIO25 tidak di-drive (buzzer hardware papan); buzzerOn tetap false,
  // sehingga field "buzzer" pada status jujur melaporkan keluaran ESP32.
}

#endif  // FLOODALERT_MODE_4LEVEL
