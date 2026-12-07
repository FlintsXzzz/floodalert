// Host tests for the pure 4-level FLOODALERT logic in firmware/FLOODALERT/logic4.h.
// No hardware: these run with `pio test -d tests/native -e native`.
#include <unity.h>
#include <limits.h>
#include "logic4.h"

void test_fa4_level_key(void) {
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(FA_NORMAL));
  TEST_ASSERT_EQUAL_STRING("waspada", faLevelKey(FA_WASPADA));
  TEST_ASSERT_EQUAL_STRING("siaga", faLevelKey(FA_SIAGA));
  TEST_ASSERT_EQUAL_STRING("bahaya", faLevelKey(FA_BAHAYA));
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(-1));
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(42));
}

void test_fa4_input_active_normal_and_invert(void) {
  FaInputConfig cfgNormal = {false};
  TEST_ASSERT_TRUE(faInputActive(true, &cfgNormal));
  TEST_ASSERT_FALSE(faInputActive(false, &cfgNormal));

  FaInputConfig cfgInvert = {true};
  TEST_ASSERT_FALSE(faInputActive(true, &cfgInvert));   // invert: aktif LOW
  TEST_ASSERT_TRUE(faInputActive(false, &cfgInvert));

  // Tanpa konfigurasi -> tidak ada invert -> aktif mengikuti raw.
  TEST_ASSERT_TRUE(faInputActive(true, nullptr));
  TEST_ASSERT_FALSE(faInputActive(false, nullptr));
}

void test_fa4_debouncer_stability(void) {
  TEST_ASSERT_TRUE(faValidDebounceNeed(1));
  TEST_ASSERT_TRUE(faValidDebounceNeed(64));
  TEST_ASSERT_FALSE(faValidDebounceNeed(0));
  TEST_ASSERT_FALSE(faValidDebounceNeed(65));

  // need=2: stabil setelah dua sampel berturut-turut sama.
  FaDebouncer d;
  faDebInit(&d, false, 2);
  TEST_ASSERT_FALSE(d.stable);
  TEST_ASSERT_FALSE(d.candidate);
  TEST_ASSERT_EQUAL_UINT(2u, d.need);

  TEST_ASSERT_FALSE(faDebUpdate(&d, true));  // kandidat berubah, belum stabil
  TEST_ASSERT_TRUE(faDebUpdate(&d, true));   // dua sampel -> stabil

  // Noise: tiga sampel tidak semua sama tidak cukup untuk stabil.
  FaDebouncer d2;
  faDebInit(&d2, false, 3);
  TEST_ASSERT_FALSE(faDebUpdate(&d2, true));  // seen=1 < 3
  TEST_ASSERT_FALSE(faDebUpdate(&d2, true));  // seen=2 < 3
  TEST_ASSERT_FALSE(faDebUpdate(&d2, false)); // kandidat reset, seen=1 < 3

  // Kandidat reset saat sampel berubah; stable menahan sampai terkonfirmasi.
  FaDebouncer d3;
  faDebInit(&d3, false, 2);
  TEST_ASSERT_FALSE(faDebUpdate(&d3, true));
  TEST_ASSERT_TRUE(faDebUpdate(&d3, true));   // stabil TRUE
  TEST_ASSERT_TRUE(faDebUpdate(&d3, false));  // kandidat balik, belum konfirmasi
  TEST_ASSERT_FALSE(faDebUpdate(&d3, false)); // konfirmasi FALSE

  faDebInit(nullptr, false, 2); // tanpa crash
  TEST_ASSERT_FALSE(faDebUpdate(nullptr, true));
}

void test_fa4_level_hysteresis(void) {
  FaLevelHysteresis h;
  faLevelHystInit(&h, FA_NORMAL);
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, h.current);

  // Naik ke SIAGA butuh `upNeed` poll stabil berturut-turut.
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(&h, FA_SIAGA, 2, 2)); // belum cukup
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faLevelHystUpdate(&h, FA_SIAGA, 2, 2)); // terkonfirmasi

  // Turun ke NORMAL butuh `downNeed` poll stabil; satu sampel tidak cukup -> tidak flap.
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faLevelHystUpdate(&h, FA_NORMAL, 2, 2)); // belum cukup turun
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(&h, FA_NORMAL, 2, 2)); // terkonfirmasi

  // Target sama dengan current mereset kandidat parsial: satu poll SIAGA,
  // lalu NORMAL (=current) harus membatalkan hitungan, sehingga konfirmasi
  // berikut tetap butuh dua poll penuh (bukan satu dari sisa hitungan lama).
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(&h, FA_SIAGA, 2, 2));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(&h, FA_NORMAL, 2, 2));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, h.candidate);
  TEST_ASSERT_FALSE(h.seen > 0);
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(&h, FA_SIAGA, 2, 2));
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faLevelHystUpdate(&h, FA_SIAGA, 2, 2));

  faLevelHystInit(nullptr, FA_NORMAL); // tanpa crash
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faLevelHystUpdate(nullptr, FA_BAHAYA, 1, 1));
}

void test_fa4_alarm_outputs(void) {
  // NORMAL: buzzer mati.
  FaAlarmOutputs out = faAlarmOutputs(FA_NORMAL, false, 0);
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, out.level);
  TEST_ASSERT_FALSE(out.buzzer);

  // WASPADA: buzzer mati.
  out = faAlarmOutputs(FA_WASPADA, false, 7777);
  TEST_ASSERT_EQUAL_INT(FA_WASPADA, out.level);
  TEST_ASSERT_FALSE(out.buzzer);

  // SIAGA: 200 ms ON / 800 ms OFF, periode 1000 ms.
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_SIAGA, false, 0).buzzer);
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_SIAGA, false, 199).buzzer);
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_SIAGA, false, 200).buzzer);
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_SIAGA, false, 999).buzzer);
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_SIAGA, false, 1000).buzzer);

  // BAHAYA: 300 ms ON / 300 ms OFF, periode 600 ms.
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_BAHAYA, false, 0).buzzer);
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_BAHAYA, false, 299).buzzer);
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_BAHAYA, false, 300).buzzer);
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_BAHAYA, false, 599).buzzer);
  TEST_ASSERT_TRUE(faAlarmOutputs(FA_BAHAYA, false, 600).buzzer);

  // silent=true: buzzer selalu mati.
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_BAHAYA, true, 0).buzzer);
  TEST_ASSERT_FALSE(faAlarmOutputs(FA_SIAGA, true, 150).buzzer);
}

void test_fa4_valid_level_and_debounce_need(void) {
  TEST_ASSERT_TRUE(faValidLevel(FA_NORMAL));
  TEST_ASSERT_TRUE(faValidLevel(FA_WASPADA));
  TEST_ASSERT_TRUE(faValidLevel(FA_SIAGA));
  TEST_ASSERT_TRUE(faValidLevel(FA_BAHAYA));
  TEST_ASSERT_FALSE(faValidLevel(-1));
  TEST_ASSERT_FALSE(faValidLevel(4));

  TEST_ASSERT_TRUE(faValidDebounceNeed(1));
  TEST_ASSERT_TRUE(faValidDebounceNeed(64));
  TEST_ASSERT_FALSE(faValidDebounceNeed(0));
  TEST_ASSERT_FALSE(faValidDebounceNeed(65));
}

void test_fa4_highest_wet_electrode_and_status_level(void) {
  // Urutan elektroda: active[0]=L1 (terendah) ... active[3]=L4 (tertinggi).
  bool none[4] = {false, false, false, false};
  TEST_ASSERT_EQUAL_INT(0, faHighestWetElectrode(&none));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faStatusLevel(&none));

  bool l1[4] = {true, false, false, false};
  TEST_ASSERT_EQUAL_INT(1, faHighestWetElectrode(&l1));
  TEST_ASSERT_EQUAL_INT(FA_WASPADA, faStatusLevel(&l1));

  // level_1 + level_2 basah (level_3/4 kering) -> water_level 2, SIAGA.
  bool l12[4] = {true, true, false, false};
  TEST_ASSERT_EQUAL_INT(2, faHighestWetElectrode(&l12));
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faStatusLevel(&l12));

  bool l123[4] = {true, true, true, false};
  TEST_ASSERT_EQUAL_INT(3, faHighestWetElectrode(&l123));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(&l123));

  bool all[4] = {true, true, true, true};
  TEST_ASSERT_EQUAL_INT(4, faHighestWetElectrode(&all));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(&all));

  bool l4only[4] = {false, false, false, true};
  TEST_ASSERT_EQUAL_INT(4, faHighestWetElectrode(&l4only));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(&l4only));

  TEST_ASSERT_EQUAL_INT(0, faHighestWetElectrode(nullptr));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faStatusLevel(nullptr));
}

void test_fa4_level_fault_gap(void) {
  // Celah = elektroda kering di bawah elektroda basah (basah di atas kering).
  bool none[4] = {false, false, false, false};
  TEST_ASSERT_FALSE(faLevelFault(&none));

  bool l1[4] = {true, false, false, false};
  TEST_ASSERT_FALSE(faLevelFault(&l1));

  bool l12[4] = {true, true, false, false};
  TEST_ASSERT_FALSE(faLevelFault(&l12));

  bool all[4] = {true, true, true, true};
  TEST_ASSERT_FALSE(faLevelFault(&all));

  bool gap1[4] = {false, true, false, false};
  TEST_ASSERT_TRUE(faLevelFault(&gap1));

  bool gap2[4] = {true, false, true, false};
  TEST_ASSERT_TRUE(faLevelFault(&gap2));

  bool gap3[4] = {false, false, false, true};
  TEST_ASSERT_TRUE(faLevelFault(&gap3));

  bool gap4[4] = {true, true, false, true};
  TEST_ASSERT_TRUE(faLevelFault(&gap4));

  TEST_ASSERT_FALSE(faLevelFault(nullptr));
}

void test_fa4_level_name_and_bar(void) {
  TEST_ASSERT_EQUAL_STRING("NORMAL", faLevelName(0));
  TEST_ASSERT_EQUAL_STRING("WASPADA", faLevelName(1));
  TEST_ASSERT_EQUAL_STRING("SIAGA", faLevelName(2));
  TEST_ASSERT_EQUAL_STRING("BAHAYA", faLevelName(3));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faLevelName(-1));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faLevelName(4));

  char bar[7];  // 6 karakter + NUL.
  faLevelBar(bar, sizeof(bar), 0);
  TEST_ASSERT_EQUAL_STRING("[----]", bar);
  faLevelBar(bar, sizeof(bar), 1);
  TEST_ASSERT_EQUAL_STRING("[#---]", bar);
  faLevelBar(bar, sizeof(bar), 2);
  TEST_ASSERT_EQUAL_STRING("[##--]", bar);
  faLevelBar(bar, sizeof(bar), 3);
  TEST_ASSERT_EQUAL_STRING("[###-]", bar);
  faLevelBar(bar, sizeof(bar), 4);
  TEST_ASSERT_EQUAL_STRING("[####]", bar);
  faLevelBar(bar, sizeof(bar), -1);
  TEST_ASSERT_EQUAL_STRING("[----]", bar);   // clamp ke 0
  faLevelBar(bar, sizeof(bar), 99);
  TEST_ASSERT_EQUAL_STRING("[####]", bar);   // clamp ke 4

  // out == nullptr -> tanpa efek (tidak crash).
  faLevelBar(nullptr, sizeof(bar), 2);
}

void test_fa4_fault_gap_all_combos(void) {
  // Semua 16 kombinasi: celah = ada elektroda basah di atas elektroda kering.
  for (int mask = 0; mask < 16; ++mask) {
    bool active[4] = {false, false, false, false};
    for (int i = 0; i < 4; ++i) {
      active[i] = ((mask >> i) & 1) != 0;
    }
    // Rumusan independen: pola kontigu dari bawah bila jumlah basah sama
    // dengan indeks tertinggi + 1; selisihnya berarti ada kering di bawah basah.
    int wetCount = 0;
    int highest = 0;
    for (int i = 0; i < 4; ++i) {
      if (active[i]) {
        ++wetCount;
        highest = i + 1;
      }
    }
    const bool expected = wetCount != highest;
    TEST_ASSERT_EQUAL(expected, faLevelFault(&active));
  }
  // Kasus terselubung: kering di atas basah bukan celah; sebaliknya ya.
  bool masked[4] = {false, true, true, true};
  TEST_ASSERT_TRUE(faLevelFault(&masked));
  bool noGap[4] = {true, true, false, false};
  TEST_ASSERT_FALSE(faLevelFault(&noGap));
  TEST_ASSERT_FALSE(faLevelFault(nullptr));
}

void test_fa4_water_level_from_active_and_label(void) {
  const char *labels[5] = {
    "NORMAL", "WASPADA", "SIAGA", "SIAGA TINGGI", "BAHAYA",
  };
  for (int n = 0; n <= 4; ++n) {
    bool active[4] = {false, false, false, false};
    for (int i = 0; i < n; ++i) active[i] = true;
    TEST_ASSERT_EQUAL_INT(n, faWaterLevelFromActive(&active));
    TEST_ASSERT_EQUAL_STRING(labels[n], faWaterLevelLabel(n));
  }
  // Level tertinggi menentukan, celah tidak mengubah hitungan dashboard.
  bool gap[4] = {false, true, false, true};
  TEST_ASSERT_EQUAL_INT(4, faWaterLevelFromActive(&gap));
  bool only2[4] = {false, false, true, false};
  TEST_ASSERT_EQUAL_INT(3, faWaterLevelFromActive(&only2));
  TEST_ASSERT_EQUAL_INT(0, faWaterLevelFromActive(nullptr));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faWaterLevelLabel(-1));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faWaterLevelLabel(5));
}

void test_fa4_fault_hold(void) {
  FaFaultHold h = {false, false, 0, 0};
  const unsigned long hold = 1150UL;
  // Tanpa celah: tidak ada fault.
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, false, 0UL, hold));
  // Celah singkat (surut air ~1 s) tidak dilaporkan.
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, true, 50UL, hold));
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, true, 1050UL, hold));
  for (unsigned long t = 1100UL; t <= 1200UL; t += 50UL) {
    TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, false, t, hold));
  }
  // Celah statis dikonfirmasi setelah hold.
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, true, 2000UL, hold));
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&h, true, 3200UL, hold));  // 1200 ms
  // Satu-dua sampel bersih tidak langsung menghapus konfirmasi.
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&h, false, 3250UL, hold));
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&h, false, 3300UL, hold));
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&h, false, 3350UL, hold));
  // Noise satu sampel di tengah celah statis tidak menunda konfirmasi.
  FaFaultHold n = {false, false, 0, 0};
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&n, true, 0UL, hold));
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&n, true, 1100UL, hold));
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&n, false, 1150UL, hold));
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&n, true, 1200UL, hold));
  // Wrap millis: mulai besar, sekarang kecil; selisih unsigned tetap benar.
  FaFaultHold w = {true, false, 0xFFFFFF00UL, 0};
  TEST_ASSERT_FALSE(faFaultHoldUpdate(&w, true, 0x00000100UL, hold));  // 512 ms
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&w, true, 0x00000500UL, hold));   // 1536 ms
  // hold 0 -> langsung dilaporkan.
  FaFaultHold z = {false, false, 0, 0};
  TEST_ASSERT_TRUE(faFaultHoldUpdate(&z, true, 5UL, 0UL));
}

void test_fa4_warning_alarm_semantics(void) {
  // Skala peringatan 0..3 dipetakan dari skala air 0..4.
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faWaterLevelToWarning(0));
  TEST_ASSERT_EQUAL_INT(FA_WASPADA, faWaterLevelToWarning(1));
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faWaterLevelToWarning(2));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faWaterLevelToWarning(3));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faWaterLevelToWarning(4));
  // Alarm aktif sejak SIAGA TINGGI (water 3), bukan hanya BAHAYA (water 4).
  TEST_ASSERT_FALSE(faWarningAlarm(faWaterLevelToWarning(2)));
  TEST_ASSERT_TRUE(faWarningAlarm(faWaterLevelToWarning(3)));
  TEST_ASSERT_TRUE(faWarningAlarm(faWaterLevelToWarning(4)));
  // Layar alarm memakai label skala air yang sama dengan skala tampilan.
  TEST_ASSERT_EQUAL_STRING("SIAGA TINGGI", faWaterLevelLabel(3));
  TEST_ASSERT_EQUAL_STRING("BAHAYA", faWaterLevelLabel(4));
}

void test_fa4_level_bar_sized_buffer(void) {
  char bar[8];
  faLevelBar(bar, sizeof(bar), 0);
  TEST_ASSERT_EQUAL_STRING("[----]", bar);
  faLevelBar(bar, sizeof(bar), 2);
  TEST_ASSERT_EQUAL_STRING("[##--]", bar);
  faLevelBar(bar, sizeof(bar), 4);
  TEST_ASSERT_EQUAL_STRING("[####]", bar);
  faLevelBar(bar, sizeof(bar), 9);
  TEST_ASSERT_EQUAL_STRING("[####]", bar);  // clamp ke 4
  faLevelBar(bar, sizeof(bar), -2);
  TEST_ASSERT_EQUAL_STRING("[----]", bar);  // clamp ke 0

  char small[6] = {'x', 'x', 'x', 'x', 'x', '\0'};
  faLevelBar(small, sizeof(small), 2);
  TEST_ASSERT_EQUAL_STRING("", small);
  char sentinel = '?';
  faLevelBar(&sentinel, 0, 2);
  TEST_ASSERT_EQUAL_INT('?', sentinel);
  faLevelBar(nullptr, 8, 2);  // tanpa efek, tidak crash
}

void test_fa4_pulse_window(void) {
  TEST_ASSERT_TRUE(FA_PULSE_WINDOW_MS == 1000UL);
  FaPulseWindow w;
  faPulseInit(&w, FA_PULSE_WINDOW_MS);
  TEST_ASSERT_FALSE(w.seen);

  // Sebelum sampel aktif pertama, tidak ada yang dianggap aktif.
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 0UL));
  TEST_ASSERT_TRUE(faPulseUpdate(&w, true, 100UL));
  TEST_ASSERT_TRUE(faPulseUpdate(&w, false, 500UL));
  // Tepat di batas jendela masih aktif; satu ms setelahnya tidak.
  TEST_ASSERT_TRUE(faPulseUpdate(&w, false, 1100UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 1101UL));
  // Sampel aktif baru menggeser jendela.
  TEST_ASSERT_TRUE(faPulseUpdate(&w, true, 2000UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 3001UL));

  // Jendela nol: hanya sampel aktif itu sendiri yang berlaku.
  FaPulseWindow zero;
  faPulseInit(&zero, 0UL);
  TEST_ASSERT_TRUE(faPulseUpdate(&zero, true, 5000UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&zero, false, 5001UL));

  // Wrap millis(): aktif dekat ULONG_MAX lalu waktu kecil pasca-wrap.
  // Pengurangan unsigned modulo lebar unsigned long memberi selisih
  // 901 ms (< jendela, tetap aktif) lalu 1101 ms (lewat jendela) —
  // berlaku di host 64-bit maupun target 32-bit dengan modulusnya masing-masing.
  FaPulseWindow wrap;
  faPulseInit(&wrap, FA_PULSE_WINDOW_MS);
  TEST_ASSERT_TRUE(faPulseUpdate(&wrap, true, ULONG_MAX - 500UL));
  TEST_ASSERT_TRUE(faPulseUpdate(&wrap, false, 400UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&wrap, false, 600UL));

  // Init ulang menghapus sampel aktif sebelumnya.
  faPulseInit(&wrap, FA_PULSE_WINDOW_MS);
  TEST_ASSERT_FALSE(wrap.seen);
  TEST_ASSERT_FALSE(faPulseUpdate(&wrap, false, 700UL));

  TEST_ASSERT_FALSE(faPulseUpdate(nullptr, true, 0UL));
  faPulseInit(nullptr, FA_PULSE_WINDOW_MS);
}

void test_fa4_level_filter(void) {
  // Filter debounce: stabil aktif hanya setelah tiga sampel aktif berturut.
  FaLevelFilter deb;
  faLevelFilterInitDebounced(&deb, 3);
  TEST_ASSERT_FALSE(deb.usePulse);
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&deb, true, 0UL));
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&deb, true, 50UL));
  TEST_ASSERT_TRUE(faLevelFilterUpdate(&deb, true, 100UL));

  // Filter pulsa: sampel aktif bertahan sampai jendela habis.
  FaLevelFilter pulse;
  faLevelFilterInitPulse(&pulse, 1000UL);
  TEST_ASSERT_TRUE(pulse.usePulse);
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&pulse, false, 0UL));
  TEST_ASSERT_TRUE(faLevelFilterUpdate(&pulse, true, 100UL));
  TEST_ASSERT_TRUE(faLevelFilterUpdate(&pulse, false, 500UL));
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&pulse, false, 1101UL));

  // Jendela berasal dari parameter wrapper, bukan konstanta diam-diam:
  // wrapper dengan jendela 0 hanya menganggap sampel aktif itu sendiri.
  FaLevelFilter pulseZero;
  faLevelFilterInitPulse(&pulseZero, 0UL);
  TEST_ASSERT_TRUE(faLevelFilterUpdate(&pulseZero, true, 5000UL));
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&pulseZero, false, 5001UL));

  TEST_ASSERT_FALSE(faLevelFilterUpdate(nullptr, true, 0UL));
  faLevelFilterInitDebounced(nullptr, 3);
  faLevelFilterInitPulse(nullptr, FA_PULSE_WINDOW_MS);
}

void test_fa4_zero_need_debouncer_inert(void) {
  // Struct nol (belum lewat faDebInit) tidak boleh menjadi pass-through:
  // need==0 menjaga stable/candidate/seen apa adanya berapa pun sampelnya.
  FaDebouncer zero = {};
  TEST_ASSERT_FALSE(faDebUpdate(&zero, true));
  TEST_ASSERT_FALSE(faDebUpdate(&zero, true));
  TEST_ASSERT_FALSE(zero.stable);
  TEST_ASSERT_FALSE(zero.candidate);
  TEST_ASSERT_EQUAL_UINT(0u, zero.seen);

  FaLevelFilter filter = {};
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&filter, true, 0UL));
  TEST_ASSERT_FALSE(faLevelFilterUpdate(&filter, true, 50UL));
  TEST_ASSERT_FALSE(filter.deb.stable);
  TEST_ASSERT_FALSE(filter.deb.candidate);
  TEST_ASSERT_EQUAL_UINT(0u, filter.deb.seen);

  // need >= 1 tetap berperilaku seperti sebelumnya.
  FaDebouncer valid = {};
  faDebInit(&valid, false, 1);
  TEST_ASSERT_TRUE(faDebUpdate(&valid, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa4_level_key);
  RUN_TEST(test_fa4_input_active_normal_and_invert);
  RUN_TEST(test_fa4_debouncer_stability);
  RUN_TEST(test_fa4_zero_need_debouncer_inert);
  RUN_TEST(test_fa4_level_hysteresis);
  RUN_TEST(test_fa4_alarm_outputs);
  RUN_TEST(test_fa4_valid_level_and_debounce_need);
  RUN_TEST(test_fa4_highest_wet_electrode_and_status_level);
  RUN_TEST(test_fa4_level_fault_gap);
  RUN_TEST(test_fa4_level_name_and_bar);
  RUN_TEST(test_fa4_fault_gap_all_combos);
  RUN_TEST(test_fa4_water_level_from_active_and_label);
  RUN_TEST(test_fa4_fault_hold);
  RUN_TEST(test_fa4_warning_alarm_semantics);
  RUN_TEST(test_fa4_level_bar_sized_buffer);
  RUN_TEST(test_fa4_pulse_window);
  RUN_TEST(test_fa4_level_filter);
  return UNITY_END();
}
