// Host tests for the pure FLOODALERT rules in firmware/FLOODALERT/logic.h.
// No hardware: these run with `pio test -d tests/native -e native`.
#include <unity.h>
#include "logic.h"

// --- ADC clamp -------------------------------------------------------------
void test_fa_clamp_adc(void) {
  TEST_ASSERT_EQUAL_INT(0, faClampAdc(-5));
  TEST_ASSERT_EQUAL_INT(4095, faClampAdc(4095));
  TEST_ASSERT_EQUAL_INT(4095, faClampAdc(5000));
}

// --- ADC median filter (5 samples; upper middle for even n) ---------------
void test_fa_median5(void) {
  int five[5] = {10, 40, 20, 30, 25};
  TEST_ASSERT_EQUAL_INT(25, faMedian5(five, 5));
  int four[4] = {1, 2, 3, 4};
  TEST_ASSERT_EQUAL_INT(3, faMedian5(four, 4));  // upper middle for even n
}

// --- ADC -> volts ----------------------------------------------------------
void test_fa_adc_to_volts(void) {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.3f, faAdcToVolts(4095, 3.3f));
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, faAdcToVolts(0, 3.3f));
}

// --- calibrated ADC window (informational volts) --------------------------
void test_fa_adc_to_volts_calibrated(void) {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.150f, faAdcToVoltsCalibrated(0, 150, 3100));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.100f, faAdcToVoltsCalibrated(4095, 150, 3100));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.150f, faAdcToVoltsCalibrated(-5, 150, 3100));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.100f, faAdcToVoltsCalibrated(5000, 150, 3100));
  TEST_ASSERT_FLOAT_WITHIN(0.0f, 0.0f, faAdcToVoltsCalibrated(100, 3100, 150));
}

// --- sensor fault predicate ------------------------------------------------
void test_fa_sensor_valid(void) {
  TEST_ASSERT_FALSE(faSensorValid(0));       // rail bawah: kabel putus
  TEST_ASSERT_FALSE(faSensorValid(8));       // dalam 8 LSB dari rail
  TEST_ASSERT_TRUE(faSensorValid(9));        // pertama yang masih sah
  TEST_ASSERT_TRUE(faSensorValid(100));
  TEST_ASSERT_TRUE(faSensorValid(3995));     // jauh dari rail atas
  TEST_ASSERT_FALSE(faSensorValid(4087));    // 8 LSB dari rail atas
  TEST_ASSERT_FALSE(faSensorValid(4095));    // rail atas: konslet
  TEST_ASSERT_FALSE(faSensorValid(-5));      // clamp ke rail bawah
  TEST_ASSERT_FALSE(faSensorValid(5000));    // clamp ke rail atas
}

// --- indikasi AMAN --------------------------------------------------------
void test_fa_green_allowed(void) {
  TEST_ASSERT_TRUE(faGreenAllowed(false, false, false));
  TEST_ASSERT_FALSE(faGreenAllowed(false, false, true));   // sensor fault
  TEST_ASSERT_FALSE(faGreenAllowed(true, false, false));   // basah
  TEST_ASSERT_FALSE(faGreenAllowed(false, true, false));   // alarm aktif
  TEST_ASSERT_FALSE(faGreenAllowed(true, true, true));     // jenuh + bahaya
}

// --- sensor polarity ------------------------------------------------------
void test_fa_apply_sensor_polarity(void) {
  TEST_ASSERT_EQUAL_INT(100, faApplySensorPolarity(100, false));
  TEST_ASSERT_EQUAL_INT(3995, faApplySensorPolarity(100, true));
}

// --- wet/dry hysteresis ---------------------------------------------------
void test_fa_wet_decision_hysteresis(void) {
  // Dry at 0 with on=2000/off=1800 stays dry.
  TEST_ASSERT_FALSE(faWetDecision(0, 2000, 1800, false));
  // raw=2000 becomes wet.
  TEST_ASSERT_TRUE(faWetDecision(2000, 2000, 1800, false));
  // raw=1900 stays wet.
  TEST_ASSERT_TRUE(faWetDecision(1900, 2000, 1800, true));
  // raw=1799 becomes dry.
  TEST_ASSERT_FALSE(faWetDecision(1799, 2000, 1800, true));
  // raw=1999 from dry stays dry.
  TEST_ASSERT_FALSE(faWetDecision(1999, 2000, 1800, false));
}

// --- threshold validation -------------------------------------------------
void test_fa_valid_threshold(void) {
  TEST_ASSERT_TRUE(faValidThreshold(2000, 1800));  // 10% gap, boundary -> accept
  TEST_ASSERT_TRUE(faValidThreshold(2000, 1600));  // 20% gap, boundary -> accept
  TEST_ASSERT_FALSE(faValidThreshold(1800, 2000));
  TEST_ASSERT_FALSE(faValidThreshold(5000, 100));
}

// --- delay seconds validation ---------------------------------------------
void test_fa_valid_delay_seconds(void) {
  TEST_ASSERT_TRUE(faValidDelaySeconds(5));
  TEST_ASSERT_TRUE(faValidDelaySeconds(200));
  TEST_ASSERT_FALSE(faValidDelaySeconds(4));
  TEST_ASSERT_FALSE(faValidDelaySeconds(201));
}

// --- energy integration --------------------------------------------------
void test_fa_energy_increment_wh(void) {
  // 5 V * 100 mA * 1 s = 5*0.1/3600 Wh.
  TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0 * 0.1 / 3600.0, faEnergyIncrementWh(5.0f, 100.0f, 1000UL));
  // Zero dt -> 0.
  TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, faEnergyIncrementWh(5.0f, 100.0f, 0UL));
}

// --- auth helpers --------------------------------------------------------
void test_fa_auth_helpers(void) {
  char out[16];
  TEST_ASSERT_TRUE(faFormatMacToken(0xAABBCCDDEEFFULL, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("aabbccddeeff", out);
  TEST_ASSERT_TRUE(faTokenEquals("aabbccddeeff", "aabbccddeeff"));
  TEST_ASSERT_FALSE(faTokenEquals("aabbccddeeff", "aabbccddee00"));
  TEST_ASSERT_FALSE(faTokenEquals(nullptr, "aabbccddeeff"));
  TEST_ASSERT_TRUE(faValidCookieValue("aabbccddeeff", 64));
  TEST_ASSERT_FALSE(faValidCookieValue("aabbccddeeff;drop", 64));
  TEST_ASSERT_FALSE(faValidCookieValue("0123456789", 5));  // overlong -> reject
  TEST_ASSERT_TRUE(faFindCookieValue("floodalert_auth=aabbccddeeff", "floodalert_auth", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("aabbccddeeff", out);
}

// --- mode helpers --------------------------------------------------------
void test_fa_mode_helpers(void) {
  TEST_ASSERT_EQUAL_INT(FA_MODE_AUTO, faParseMode("auto"));
  TEST_ASSERT_EQUAL_INT(FA_MODE_SILENT, faParseMode("silent"));
  TEST_ASSERT_EQUAL_INT(FA_MODE_TEST, faParseMode("test"));
  TEST_ASSERT_EQUAL_INT(-1, faParseMode("unknown"));
  TEST_ASSERT_EQUAL_STRING("silent", faModeKeyFor(FA_MODE_SILENT));
  TEST_ASSERT_EQUAL_INT(FA_MODE_AUTO, faCycleModeValue(FA_MODE_TEST));
}

// --- MQTT / Home Assistant contract --------------------------------------
void test_fa_mqtt_contract(void) {
  // Exactly nine entities, pinned ids.
  size_t count = 0;
  const FaMqttEntity *e = faMqttEntities(&count);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_EQUAL_size_t(9u, count);
  const char *ids[9] = {"alarm", "wet", "sensor_raw", "sensor_v", "led_red", "led_green", "buzzer", "power_mw", "energy_wh"};
  bool seen[9] = {false};
  for (size_t i = 0; i < count; ++i) {
    TEST_ASSERT_NOT_NULL(e[i].id);
    TEST_ASSERT_NOT_NULL(e[i].name);
    TEST_ASSERT_NOT_NULL(e[i].valueTemplate);
    for (int j = 0; j < 9; ++j) {
      if (strcmp(e[i].id, ids[j]) == 0) seen[j] = true;
    }
  }
  for (int j = 0; j < 9; ++j) TEST_ASSERT_TRUE_MESSAGE(seen[j], "missing MQTT entity id");

  // Backoff: 2 s initial, doubles up to the cap.
  TEST_ASSERT_EQUAL_UINT32(2000UL, faMqttNextBackoffMs(0));
  TEST_ASSERT_EQUAL_UINT32(4000UL, faMqttNextBackoffMs(1));
  TEST_ASSERT_EQUAL_UINT32(8000UL, faMqttNextBackoffMs(2));
  TEST_ASSERT_EQUAL_UINT32(16000UL, faMqttNextBackoffMs(3));
  TEST_ASSERT_EQUAL_UINT32(30000UL, faMqttNextBackoffMs(4));
  TEST_ASSERT_EQUAL_UINT32(30000UL, faMqttNextBackoffMs(99));

  // Topic prefixes default to floodalert / homeassistant. The state topic is
  // shared via FA_MQTT_TOPIC_* constants between the topic generator and the
  // discovery config, so they cannot drift.
  char out[128];
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_TELE, "ab12cd", "ab12cd", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/state", out);
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_LWT, "ab12cd", "ab12cd", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/will", out);
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_DISCOVERY, "ab12cd", "power", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("homeassistant/ab12cd/power/config", out);

  // Retained discovery config builds for an entity; its state topic must equal
  // the topic the device generates (cross-check, no drift).
  char cfg[1024];
  const FaMqttEntity *e0 = faMqttEntities(nullptr);
  const size_t cfgLen = faBuildDiscoveryConfig(&e0[0], "ab12cd", cfg, sizeof(cfg));
  TEST_ASSERT_TRUE(cfgLen > 0);
  cfg[cfgLen] = '\0';
  TEST_ASSERT_NOT_NULL(strstr(cfg, "\"unique_id\":\"floodalert_ab12cd_alarm\""));
  char stateTopic[128];
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_TELE, "ab12cd", "ab12cd", stateTopic, sizeof(stateTopic)));
  TEST_ASSERT_NOT_NULL(strstr(cfg, stateTopic));
  char lwtTopic[128];
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_LWT, "ab12cd", "ab12cd", lwtTopic, sizeof(lwtTopic)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/will", lwtTopic);
  TEST_ASSERT_NOT_NULL(strstr(cfg, lwtTopic));
}


static void test_fa_origin_allowed() {
  TEST_ASSERT_TRUE(faOriginAllowed("http://192.168.1.1", "192.168.1.1"));
  TEST_ASSERT_TRUE(faOriginAllowed("http://192.168.1.1:80", "192.168.1.1"));
  TEST_ASSERT_TRUE(faOriginAllowed("https://floodalert.local:443", "floodalert.local"));
  TEST_ASSERT_TRUE(faOriginAllowed("http://FloodAlert.local", "floodalert.local"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://evil192.168.1.1", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1.evil.test", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://user@192.168.1.1", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1/path", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("ftp://192.168.1.1", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1", ""));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:8080", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("not-a-url", "192.168.1.1"));
}

static void test_fa_pad_row() {
  char line[21];
  TEST_ASSERT_TRUE(faPadRow("OK", line, sizeof(line), 20));
  TEST_ASSERT_EQUAL_STRING("OK                  ", line);
  TEST_ASSERT_TRUE(faPadRow("1234567890123456789012345", line, sizeof(line), 20));
  TEST_ASSERT_EQUAL_STRING("12345678901234567890", line);
  char small[20];
  TEST_ASSERT_FALSE(faPadRow("x", small, sizeof(small), 20));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa_clamp_adc);
  RUN_TEST(test_fa_median5);
  RUN_TEST(test_fa_adc_to_volts);
  RUN_TEST(test_fa_adc_to_volts_calibrated);
  RUN_TEST(test_fa_sensor_valid);
  RUN_TEST(test_fa_green_allowed);
  RUN_TEST(test_fa_apply_sensor_polarity);
  RUN_TEST(test_fa_wet_decision_hysteresis);
  RUN_TEST(test_fa_valid_threshold);
  RUN_TEST(test_fa_valid_delay_seconds);
  RUN_TEST(test_fa_energy_increment_wh);
  RUN_TEST(test_fa_auth_helpers);
  RUN_TEST(test_fa_mode_helpers);
  RUN_TEST(test_fa_mqtt_contract);
  RUN_TEST(test_fa_origin_allowed);
  RUN_TEST(test_fa_pad_row);
  return UNITY_END();
}
