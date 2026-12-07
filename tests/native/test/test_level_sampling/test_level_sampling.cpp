// Tes integrasi murni mode 4-level: filter per kanal, histeresis, fault hold,
// dan jembatan ke wet/alarm. Tidak memerlukan Arduino.
#include <unity.h>

#include "logic.h"
#include "logic4.h"

static const int STROBE = 2;  // GPIO34 = L3

static void initDefault(FaLevelRuntime *rt) {
  faLevelRuntimeInit(rt, true, STROBE, 1000UL, 3u);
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

void test_level_runtime_uninitialized_is_inert(void) {
  FaLevelRuntime rt = {};
  bool raw[FA_LEVEL_COUNT] = {false, false, false, false};
  const FaLevelReading r = faLevelRuntimeUpdate(&rt, raw, 0, FA_MODE_AUTO, 1150UL);
  TEST_ASSERT_FALSE(r.alarm);
  TEST_ASSERT_FALSE(r.wet);
  TEST_ASSERT_EQUAL_INT(0, r.water);
  TEST_ASSERT_FALSE(rt.initialized);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_level_runtime_init_filter_choice);
  RUN_TEST(test_level_runtime_invert_and_debounce);
  RUN_TEST(test_level_runtime_recede_transient_has_no_fault);
  RUN_TEST(test_level_runtime_static_gap_confirms_fault);
  RUN_TEST(test_level_runtime_alarm_semantics);
  RUN_TEST(test_level_runtime_uninitialized_is_inert);
  return UNITY_END();
}
