// Host tests for firmware/FLOODALERT/status_json.h (default 1-level shape).
// No hardware: these run with `pio test -d tests/native -e native`.
#include <unity.h>
#include <string.h>
#include "status_json.h"

static FaStatusSnapshot makeBaseSnapshot(void) {
  FaStatusSnapshot s;
  memset(&s, 0, sizeof(s));
  s.sensor_raw = 2048;
  s.sensor_v = 1.65f;
  s.wet = true;
  s.led_red = true;
  s.sensor_on = 2000;
  s.sensor_off = 1800;
  s.lcd_ok = true;
  s.lcd_addr = 0x27;
  s.uptime_s = 3661;
  s.mode = FA_MODE_AUTO;
  s.delay_s = 5;
  s.boot_phase = FA_STATUS_BOOT_READY;
  s.i2c_devices = 2;
  s.net_state = FA_NET_STA;
  s.mqtt_enabled = true;
  s.hist_len = 3;
  return s;
}

static const char kBaseGolden[] =
    "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
    "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
    "\"sensor_on\":2000,\"sensor_off\":1800,"
    "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
    "\"mode\":\"auto\",\"delay_s\":5,"
    "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
    "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3}";

void test_fa_status_base_golden(void) {
  FaStatusSnapshot s = makeBaseSnapshot();
  char buf[2048];
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(kBaseGolden, buf);
}

void test_fa_status_boot_phases_and_ap_state_golden(void) {
  FaStatusSnapshot s = makeBaseSnapshot();
  char buf[2048];

  s.boot_phase = FA_STATUS_BOOT_WIFI;
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"wifi\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3}",
      buf);

  s.boot_phase = FA_STATUS_BOOT_I2C;
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"i2c\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3}",
      buf);

  s.boot_phase = FA_STATUS_BOOT_READY;
  s.net_state = FA_NET_AP;
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"ap\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3}",
      buf);
}

void test_fa_status_mqtt_aliases(void) {
  FaStatusSnapshot s = makeBaseSnapshot();
  char buf[2048];
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), true));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3,"
      "\"led_red\":true,\"led_green\":false}",
      buf);
}

void test_fa_status_truncation(void) {
  FaStatusSnapshot s = makeBaseSnapshot();
  char tiny[8];
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, tiny, sizeof(tiny), false));
  char buf[2048];
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, buf, 0, false));
}

void test_fa_status_null_inputs(void) {
  FaStatusSnapshot s = makeBaseSnapshot();
  char buf[2048];
  TEST_ASSERT_FALSE(faStatusJsonRender(nullptr, buf, sizeof(buf), false));
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, nullptr, sizeof(buf), false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa_status_base_golden);
  RUN_TEST(test_fa_status_boot_phases_and_ap_state_golden);
  RUN_TEST(test_fa_status_mqtt_aliases);
  RUN_TEST(test_fa_status_truncation);
  RUN_TEST(test_fa_status_null_inputs);
  return UNITY_END();
}
