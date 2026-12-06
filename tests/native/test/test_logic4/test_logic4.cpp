// Host tests for the pure 4-level FLOODALERT logic in firmware/FLOODALERT/logic4.h.
// No hardware: these run with `pio test -d tests/native -e native`.
#include <unity.h>
#include "logic4.h"

void test_fa4_level_key(void) {
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(FA_NORMAL));
  TEST_ASSERT_EQUAL_STRING("waspada", faLevelKey(FA_WASPADA));
  TEST_ASSERT_EQUAL_STRING("siaga", faLevelKey(FA_SIAGA));
  TEST_ASSERT_EQUAL_STRING("bahaya", faLevelKey(FA_BAHAYA));
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(-1));
  TEST_ASSERT_EQUAL_STRING("normal", faLevelKey(42));
}

void test_fa4_highest_active_level_all_combos(void) {
  // Semua 16 kombinasi keempat saluran aktif -> tingkat tertinggi.
  for (int mask = 0; mask < 16; ++mask) {
    bool active[4] = {false, false, false, false};
    for (int i = 0; i < 4; ++i) {
      active[i] = ((mask >> i) & 1) != 0;
    }
    int expected = FA_NORMAL;
    for (int i = 3; i >= 0; --i) {
      if ((mask & (1 << i)) != 0) {
        expected = i;
        break;
      }
    }
    TEST_ASSERT_EQUAL_INT(expected, faHighestActiveLevel(active));
  }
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
  TEST_ASSERT_EQUAL_INT(0, faHighestWetElectrode(none));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faStatusLevel(none));

  bool l1[4] = {true, false, false, false};
  TEST_ASSERT_EQUAL_INT(1, faHighestWetElectrode(l1));
  TEST_ASSERT_EQUAL_INT(FA_WASPADA, faStatusLevel(l1));

  // level_1 + level_2 basah (level_3/4 kering) -> water_level 2, SIAGA.
  bool l12[4] = {true, true, false, false};
  TEST_ASSERT_EQUAL_INT(2, faHighestWetElectrode(l12));
  TEST_ASSERT_EQUAL_INT(FA_SIAGA, faStatusLevel(l12));

  bool l123[4] = {true, true, true, false};
  TEST_ASSERT_EQUAL_INT(3, faHighestWetElectrode(l123));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(l123));

  bool all[4] = {true, true, true, true};
  TEST_ASSERT_EQUAL_INT(4, faHighestWetElectrode(all));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(all));

  bool l4only[4] = {false, false, false, true};
  TEST_ASSERT_EQUAL_INT(4, faHighestWetElectrode(l4only));
  TEST_ASSERT_EQUAL_INT(FA_BAHAYA, faStatusLevel(l4only));

  TEST_ASSERT_EQUAL_INT(0, faHighestWetElectrode(nullptr));
  TEST_ASSERT_EQUAL_INT(FA_NORMAL, faStatusLevel(nullptr));
}

void test_fa4_level_fault_gap(void) {
  // Celah = elektroda kering di bawah elektroda basah (basah di atas kering).
  bool none[4] = {false, false, false, false};
  TEST_ASSERT_FALSE(faLevelFault(none));

  bool l1[4] = {true, false, false, false};
  TEST_ASSERT_FALSE(faLevelFault(l1));

  bool l12[4] = {true, true, false, false};
  TEST_ASSERT_FALSE(faLevelFault(l12));

  bool all[4] = {true, true, true, true};
  TEST_ASSERT_FALSE(faLevelFault(all));

  bool gap1[4] = {false, true, false, false};
  TEST_ASSERT_TRUE(faLevelFault(gap1));

  bool gap2[4] = {true, false, true, false};
  TEST_ASSERT_TRUE(faLevelFault(gap2));

  bool gap3[4] = {false, false, false, true};
  TEST_ASSERT_TRUE(faLevelFault(gap3));

  bool gap4[4] = {true, true, false, true};
  TEST_ASSERT_TRUE(faLevelFault(gap4));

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
    bool expected = false;
    bool sawDry = false;
    for (int i = 0; i < 4; ++i) {
      if (!active[i]) {
        sawDry = true;
      } else if (sawDry) {
        expected = true;
      }
    }
    TEST_ASSERT_EQUAL(expected, faLevelFault(active));
  }
  // Kasus terselubung: kering di atas basah bukan celah; sebaliknya ya.
  bool masked[4] = {false, true, true, true};
  TEST_ASSERT_TRUE(faLevelFault(masked));
  bool noGap[4] = {true, true, false, false};
  TEST_ASSERT_FALSE(faLevelFault(noGap));
  TEST_ASSERT_FALSE(faLevelFault(nullptr));
}

void test_fa4_water_level_from_active_and_label(void) {
  const char *labels[5] = {
    "NORMAL", "WASPADA", "SIAGA", "SIAGA TINGGI", "BAHAYA",
  };
  for (int n = 0; n <= 4; ++n) {
    bool active[4] = {false, false, false, false};
    for (int i = 0; i < n; ++i) active[i] = true;
    TEST_ASSERT_EQUAL_INT(n, faWaterLevelFromActive(active));
    TEST_ASSERT_EQUAL_STRING(labels[n], faWaterLevelLabel(n));
  }
  // Level tertinggi menentukan, celah tidak mengubah hitungan dashboard.
  bool gap[4] = {false, true, false, true};
  TEST_ASSERT_EQUAL_INT(4, faWaterLevelFromActive(gap));
  bool only2[4] = {false, false, true, false};
  TEST_ASSERT_EQUAL_INT(3, faWaterLevelFromActive(only2));
  TEST_ASSERT_EQUAL_INT(0, faWaterLevelFromActive(nullptr));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faWaterLevelLabel(-1));
  TEST_ASSERT_EQUAL_STRING("NORMAL", faWaterLevelLabel(5));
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

void test_fa4_all_active_fault(void) {
  // Semua aktif = fault tersendiri, beda dari faLevelFault (celah) yang tetap false.
  bool all[4] = {true, true, true, true};
  TEST_ASSERT_TRUE(faAllActiveFault(all));
  TEST_ASSERT_FALSE(faLevelFault(all));  // perbedaan sengaja dikunci di sini

  // Tiga dari empat aktif (satu saluran kering) bukan pola semua-aktif.
  bool missing1[4] = {false, true, true, true};
  bool missing2[4] = {true, false, true, true};
  bool missing3[4] = {true, true, false, true};
  bool missing4[4] = {true, true, true, false};
  TEST_ASSERT_FALSE(faAllActiveFault(missing1));
  TEST_ASSERT_FALSE(faAllActiveFault(missing2));
  TEST_ASSERT_FALSE(faAllActiveFault(missing3));
  TEST_ASSERT_FALSE(faAllActiveFault(missing4));

  bool none[4] = {false, false, false, false};
  TEST_ASSERT_FALSE(faAllActiveFault(none));
  TEST_ASSERT_FALSE(faAllActiveFault(nullptr));  // tanpa crash
}

void test_fa4_pulse_window(void) {
  FaPulseWindow w;
  faPulseInit(&w);
  TEST_ASSERT_FALSE(w.seen);

  // Sebelum sampel aktif pertama, tidak ada yang dianggap aktif.
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 0UL, 1000UL));
  TEST_ASSERT_TRUE(faPulseUpdate(&w, true, 100UL, 1000UL));
  TEST_ASSERT_TRUE(faPulseUpdate(&w, false, 500UL, 1000UL));
  // Tepat di batas jendela masih aktif; satu ms setelahnya tidak.
  TEST_ASSERT_TRUE(faPulseUpdate(&w, false, 1100UL, 1000UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 1101UL, 1000UL));
  // Sampel aktif baru menggeser jendela.
  TEST_ASSERT_TRUE(faPulseUpdate(&w, true, 2000UL, 1000UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&w, false, 3001UL, 1000UL));

  // Jendela nol: hanya sampel aktif itu sendiri yang berlaku.
  FaPulseWindow zero;
  faPulseInit(&zero);
  TEST_ASSERT_TRUE(faPulseUpdate(&zero, true, 5000UL, 0UL));
  TEST_ASSERT_FALSE(faPulseUpdate(&zero, false, 5001UL, 0UL));

  // Window null -> false tanpa crash (update maupun init).
  TEST_ASSERT_FALSE(faPulseUpdate(nullptr, true, 0UL, 1000UL));
  faPulseInit(nullptr);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa4_level_key);
  RUN_TEST(test_fa4_highest_active_level_all_combos);
  RUN_TEST(test_fa4_input_active_normal_and_invert);
  RUN_TEST(test_fa4_debouncer_stability);
  RUN_TEST(test_fa4_level_hysteresis);
  RUN_TEST(test_fa4_alarm_outputs);
  RUN_TEST(test_fa4_valid_level_and_debounce_need);
  RUN_TEST(test_fa4_highest_wet_electrode_and_status_level);
  RUN_TEST(test_fa4_level_fault_gap);
  RUN_TEST(test_fa4_level_name_and_bar);
  RUN_TEST(test_fa4_fault_gap_all_combos);
  RUN_TEST(test_fa4_water_level_from_active_and_label);
  RUN_TEST(test_fa4_level_bar_sized_buffer);
  RUN_TEST(test_fa4_all_active_fault);
  RUN_TEST(test_fa4_pulse_window);
  return UNITY_END();
}
