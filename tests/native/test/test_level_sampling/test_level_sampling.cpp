// Tes integrasi murni mode 4-level: filter per kanal, histeresis, fault hold,
// dan jembatan ke wet/alarm. Tidak memerlukan Arduino.
#include <unity.h>

#include "logic.h"
#include "logic4.h"
#include "pin_profile.h"

static const int STROBE = 3;  // profil MiniKit: L4 (GPIO32) adalah strobo

static void initDefault(FaLevelRuntime *rt) {
  FaInputConfig cfg[FA_LEVEL_COUNT];
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) cfg[i].invert = true;
  faLevelRuntimeInit(rt, cfg, STROBE, 1000UL, 3u);
}

// invert=true: elektroda basah = raw LOW.
static FaLevelReading sample(FaLevelRuntime *rt, bool l1, bool l2, bool l3,
                             bool l4, unsigned long now, bool testMode = false) {
  bool raw[FA_LEVEL_COUNT] = {!l1, !l2, !l3, !l4};
  return faLevelRuntimeUpdate(rt, raw, now, testMode, 1150UL);
}

void test_level_runtime_init_filter_choice(void) {
  FaLevelRuntime rt;
  initDefault(&rt);
  TEST_ASSERT_TRUE(rt.initialized);
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    TEST_ASSERT_TRUE(rt.cfg[i].invert);
    if (i == STROBE) {
      TEST_ASSERT_TRUE(rt.filter[i].usePulse);
    } else {
      TEST_ASSERT_FALSE(rt.filter[i].usePulse);
      TEST_ASSERT_EQUAL_UINT(3u, rt.filter[i].deb.need);
    }
  }
}

void test_level_runtime_invert_and_debounce(void) {
  FaLevelRuntime rt;
  initDefault(&rt);
  unsigned long now = 0;
  TEST_ASSERT_FALSE(sample(&rt, false, false, false, false, now).active[0]);
  // Basah butuh 3 sampel stabil.
  TEST_ASSERT_FALSE(sample(&rt, true, false, false, false, now += 50).active[0]);
  TEST_ASSERT_FALSE(sample(&rt, true, false, false, false, now += 50).active[0]);
  TEST_ASSERT_TRUE(sample(&rt, true, false, false, false, now += 50).active[0]);
  // Kering juga butuh 3 sampel.
  TEST_ASSERT_TRUE(sample(&rt, false, false, false, false, now += 50).active[0]);
  TEST_ASSERT_TRUE(sample(&rt, false, false, false, false, now += 50).active[0]);
  TEST_ASSERT_FALSE(sample(&rt, false, false, false, false, now += 50).active[0]);
  // Invert per jalur: kanal 0 aktif-HIGH, kanal 1 aktif-LOW.
  FaLevelRuntime mixed;
  FaInputConfig cfg[FA_LEVEL_COUNT];
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) cfg[i].invert = (i != 0);
  faLevelRuntimeInit(&mixed, cfg, 3, 1000UL, 3u);
  FaLevelReading mr = {};
  for (int i = 0; i < 3; ++i) {
    bool raw[FA_LEVEL_COUNT] = {true, false, true, true};
    mr = faLevelRuntimeUpdate(&mixed, raw, now += 50, false, 1150UL);
  }
  TEST_ASSERT_TRUE(mr.active[0]);   // raw HIGH, tanpa invert
  TEST_ASSERT_TRUE(mr.active[1]);   // raw LOW, invert
  TEST_ASSERT_FALSE(mr.active[2]);  // raw HIGH, invert
}

void test_level_runtime_recede_transient_has_no_fault(void) {
  FaLevelRuntime rt;
  initDefault(&rt);
  unsigned long now = 0;
  for (int i = 0; i < 10; ++i) sample(&rt, true, true, true, false, now += 50);
  // Air surut: L2 kering lebih dulu, L3 masih ditahan jendela pulsa 1 s.
  FaLevelReading r = {};
  for (int i = 0; i < 20; ++i) r = sample(&rt, true, false, true, false, now += 50);
  TEST_ASSERT_FALSE(r.fault);
  // Setelah L3 melewati jendela, pola kembali konsisten.
  for (int i = 0; i < 30; ++i) r = sample(&rt, true, false, false, false, now += 50);
  TEST_ASSERT_FALSE(r.fault);
  TEST_ASSERT_EQUAL_INT(1, r.water);
}

void test_level_runtime_static_gap_confirms_fault(void) {
  FaLevelRuntime rt;
  initDefault(&rt);
  unsigned long now = 0;
  FaLevelReading r = {};
  // L1 kering di bawah L2 basah: celah statis.
  for (int i = 0; i < 30; ++i) r = sample(&rt, false, true, false, false, now += 50);
  TEST_ASSERT_TRUE(r.fault);
  // L1 basah lagi: debounce 3 sampel + pembersihan fault 3 sampel.
  for (int i = 0; i < 6; ++i) r = sample(&rt, true, true, false, false, now += 50);
  TEST_ASSERT_FALSE(r.fault);
}

void test_level_runtime_alarm_semantics(void) {
  FaLevelRuntime rt;
  initDefault(&rt);
  unsigned long now = 0;
  FaLevelReading r = {};
  // L3 = SIAGA TINGGI: sudah alarm walau label bukan BAHAYA.
  for (int i = 0; i < 5; ++i) r = sample(&rt, false, false, true, false, now += 50);
  TEST_ASSERT_TRUE(r.alarm);
  TEST_ASSERT_EQUAL_INT(3, r.water);
  TEST_ASSERT_EQUAL_STRING("SIAGA TINGGI", faWaterLevelLabel(r.water));
  // L2 = SIAGA: basah tetapi belum alarm. Jendela pulsa L3 harus lewat dulu.
  for (int i = 0; i < 30; ++i) r = sample(&rt, false, true, false, false, now += 50);
  TEST_ASSERT_FALSE(r.alarm);
  TEST_ASSERT_TRUE(r.wet);
  // Mode TEST memaksa alarm walau semua kering.
  for (int i = 0; i < 5; ++i) r = sample(&rt, false, false, false, false, now += 50, true);
  TEST_ASSERT_TRUE(r.alarm);
}

void test_level_runtime_uninitialized_is_not_safe(void) {
  FaLevelRuntime rt = {};
  bool raw[FA_LEVEL_COUNT] = {false, false, false, false};
  const FaLevelReading r = faLevelRuntimeUpdate(&rt, raw, 0, false, 1150UL);
  // Belum siap tidak boleh dilaporkan sebagai AMAN tanpa fault.
  TEST_ASSERT_TRUE(r.fault);
  TEST_ASSERT_FALSE(r.alarm);
  TEST_ASSERT_EQUAL_INT(0, r.water);
  TEST_ASSERT_FALSE(rt.initialized);
}

void test_pin_profile_pins_and_strobe(void) {
  const int expectedDefault[FA_LEVEL_COUNT] = {32, 33, 34, 35};
  const int expectedMinikit[FA_LEVEL_COUNT] = {25, 18, 27, 32};
  for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
    TEST_ASSERT_EQUAL_INT(expectedDefault[i], faLevelPins(FA_PINS_DEFAULT)[i]);
    TEST_ASSERT_EQUAL_INT(expectedMinikit[i], faLevelPins(FA_PINS_MINIKIT)[i]);
    // VERIFIKASI sementara: asumsi aktif-LOW untuk semua jalur.
    TEST_ASSERT_TRUE(faLevelInvert(FA_PINS_MINIKIT, i));
  }
  TEST_ASSERT_EQUAL_INT(2, faLevelStrobeIndex(FA_PINS_DEFAULT));   // L3 GPIO34
  TEST_ASSERT_EQUAL_INT(3, faLevelStrobeIndex(FA_PINS_MINIKIT));   // L4 GPIO32
}

void test_pin_profile_forbidden_and_unique(void) {
  const FaPinProfile profiles[2] = {FA_PINS_DEFAULT, FA_PINS_MINIKIT};
  for (int p = 0; p < 2; ++p) {
    const int *pins = faLevelPins(profiles[p]);
    for (int i = 0; i < FA_LEVEL_COUNT; ++i) {
      TEST_ASSERT_TRUE(pins[i] >= 0 && pins[i] <= 39);
      TEST_ASSERT_FALSE(faPinForbiddenForSignal(pins[i]));
      for (int j = i + 1; j < FA_LEVEL_COUNT; ++j) {
        TEST_ASSERT_NOT_EQUAL(pins[i], pins[j]);
      }
    }
  }
  TEST_ASSERT_TRUE(faPinForbiddenForSignal(6));   // SD0/flash
  TEST_ASSERT_TRUE(faPinForbiddenForSignal(11));  // CMD/flash
  TEST_ASSERT_TRUE(faPinForbiddenForSignal(12));  // strapping MTDI
  TEST_ASSERT_FALSE(faPinForbiddenForSignal(18));
  TEST_ASSERT_FALSE(faPinForbiddenForSignal(25));
  TEST_ASSERT_FALSE(faPinForbiddenForSignal(32));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_level_runtime_init_filter_choice);
  RUN_TEST(test_level_runtime_invert_and_debounce);
  RUN_TEST(test_level_runtime_recede_transient_has_no_fault);
  RUN_TEST(test_level_runtime_static_gap_confirms_fault);
  RUN_TEST(test_level_runtime_alarm_semantics);
  RUN_TEST(test_level_runtime_uninitialized_is_not_safe);
  RUN_TEST(test_pin_profile_pins_and_strobe);
  RUN_TEST(test_pin_profile_forbidden_and_unique);
  return UNITY_END();
}
