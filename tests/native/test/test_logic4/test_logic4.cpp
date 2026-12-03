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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa4_level_key);
  RUN_TEST(test_fa4_highest_active_level_all_combos);
  RUN_TEST(test_fa4_input_active_normal_and_invert);
  RUN_TEST(test_fa4_debouncer_stability);
  RUN_TEST(test_fa4_level_hysteresis);
  RUN_TEST(test_fa4_alarm_outputs);
  RUN_TEST(test_fa4_valid_level_and_debounce_need);
  return UNITY_END();
}
