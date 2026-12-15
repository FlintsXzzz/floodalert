// Host tests for firmware/FLOODALERT/status_json.h under
// FLOODALERT_MODE_4LEVEL (35-key shape). The define must precede the
// include so this translation unit renders the segment.
// No hardware: these run with `pio test -d tests/native -e native`.
#define FLOODALERT_MODE_4LEVEL 1
#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "status_json.h"

static FaStatusSnapshot makeFourLevelSnapshot(void) {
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
  s.device_id = "a1b2c3";
  s.water_level = 2;
  s.level_active[0] = true;
  s.level_active[1] = true;
  snprintf(s.wifi_ssid, sizeof(s.wifi_ssid), "%s", "LabAP");
  s.wifi_rssi = -55;
  s.firmware = "v0.2.0";
  snprintf(s.ip, sizeof(s.ip), "%s", "192.0.2.42");
  return s;
}

static const char kBasePrefix[] =
    "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
    "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
    "\"sensor_on\":2000,\"sensor_off\":1800,"
    "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
    "\"mode\":\"auto\",\"delay_s\":5,"
    "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
    "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3,"
    "\"device_id\":\"a1b2c3\",\"online\":true,\"water_level\":2,"
    "\"sensors\":{\"level_1\":true,\"level_2\":true,\"level_3\":false,"
    "\"level_4\":false},"
    "\"status\":\"SIAGA\",\"timestamp\":\"3661\","
    "\"wifi\":{\"mode\":\"sta\",\"ssid\":\"LabAP\",\"rssi\":-55},"
    "\"firmware\":\"v0.2.0\",\"ip\":\"192.0.2.42\"}";

void test_fa_status4_golden(void) {
  FaStatusSnapshot s = makeFourLevelSnapshot();
  char buf[2048];
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(kBasePrefix, buf);
}

void test_fa_status4_escaped_ssid_golden(void) {
  FaStatusSnapshot s = makeFourLevelSnapshot();
  // Tiga kelas byte yang wajib di-escape: tanda kutip, backslash, kontrol.
  snprintf(s.wifi_ssid, sizeof(s.wifi_ssid), "%s", "Lab\"Room\\5\n\x01");
  char buf[2048];
  TEST_ASSERT_TRUE(faStatusJsonRender(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3,"
      "\"device_id\":\"a1b2c3\",\"online\":true,\"water_level\":2,"
      "\"sensors\":{\"level_1\":true,\"level_2\":true,\"level_3\":false,"
      "\"level_4\":false},"
      "\"status\":\"SIAGA\",\"timestamp\":\"3661\","
      "\"wifi\":{\"mode\":\"sta\","
      "\"ssid\":\"Lab\\\"Room\\\\5\\u000A\\u0001\",\"rssi\":-55},"
      "\"firmware\":\"v0.2.0\",\"ip\":\"192.0.2.42\"}",
      buf);
}

void test_fa_status4_escape_helper_and_overflow(void) {
  char out[64];
  TEST_ASSERT_TRUE(faStatusJsonEscape(nullptr, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("", out);
  TEST_ASSERT_TRUE(faStatusJsonEscape("plain", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("plain", out);
  TEST_ASSERT_TRUE(faStatusJsonEscape("a\"b\\c\n\t\x01", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c\\u000A\\u0009\\u0001", out);

  // Bukan truncate: nilai yang tidak muat menggagalkan helper dan render.
  TEST_ASSERT_FALSE(faStatusJsonEscape("abcd", out, 4));
  TEST_ASSERT_FALSE(faStatusJsonEscape("\"\"\"\"", out, 4));
  TEST_ASSERT_FALSE(faStatusJsonEscape("x", out, 0));
  TEST_ASSERT_FALSE(faStatusJsonEscape("x", nullptr, sizeof(out)));

  FaStatusSnapshot s = makeFourLevelSnapshot();
  char longId[301];
  memset(longId, '"', 300);
  longId[300] = '\0';
  s.device_id = longId;  // 300 tanda kutip -> 600 byte ter-escape > buffer 256
  char buf[2048];
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, buf, sizeof(buf), false));
}

void test_fa_status4_public_redacts_network(void) {
  FaStatusSnapshot s = makeFourLevelSnapshot();
  char buf[2048];
  TEST_ASSERT_TRUE(faStatusJsonRenderPublic(&s, buf, sizeof(buf), false));
  TEST_ASSERT_EQUAL_STRING(
      "{\"sensor_raw\":2048,\"sensor_v\":1.650,\"wet\":true,\"alarm\":false,"
      "\"sensor_fault\":false,\"led\":true,\"buzzer\":false,"
      "\"sensor_on\":2000,\"sensor_off\":1800,"
      "\"lcd\":true,\"lcd_addr\":\"0x27\",\"uptime_s\":3661,"
      "\"mode\":\"auto\",\"delay_s\":5,"
      "\"boot_phase\":\"ready\",\"i2c_devices\":2,\"wifi_state\":\"sta\","
      "\"ota_enabled\":false,\"mqtt_enabled\":true,\"hist_len\":3,"
      "\"online\":true,\"water_level\":2,"
      "\"sensors\":{\"level_1\":true,\"level_2\":true,\"level_3\":false,"
      "\"level_4\":false},"
      "\"status\":\"SIAGA\",\"timestamp\":\"3661\","
      "\"wifi\":{\"mode\":\"sta\"},"
      "\"firmware\":\"v0.2.0\"}",
      buf);
  // Identitas jaringan tidak boleh bocor lewat jalur publik.
  TEST_ASSERT_NULL(strstr(buf, "LabAP"));
  TEST_ASSERT_NULL(strstr(buf, "192.0.2.42"));
  TEST_ASSERT_NULL(strstr(buf, "a1b2c3"));

  // Nilai yang terlalu panjang untuk di-escape tidak menggagalkan render
  // publik karena bidang itu memang tidak dirender.
  char longId[301];
  memset(longId, '"', 300);
  longId[300] = '\0';
  s.device_id = longId;
  TEST_ASSERT_TRUE(faStatusJsonRenderPublic(&s, buf, sizeof(buf), false));
  // Tampilan berhak tetap menolak nilai yang tidak muat.
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, buf, sizeof(buf), false));
}

void test_fa_status4_mqtt_aliases(void) {
  FaStatusSnapshot s = makeFourLevelSnapshot();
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
      "\"device_id\":\"a1b2c3\",\"online\":true,\"water_level\":2,"
      "\"sensors\":{\"level_1\":true,\"level_2\":true,\"level_3\":false,"
      "\"level_4\":false},"
      "\"status\":\"SIAGA\",\"timestamp\":\"3661\","
      "\"wifi\":{\"mode\":\"sta\",\"ssid\":\"LabAP\",\"rssi\":-55},"
      "\"firmware\":\"v0.2.0\",\"ip\":\"192.0.2.42\","
      "\"led_red\":true,\"led_green\":false}",
      buf);
}

void test_fa_status4_truncation_and_null(void) {
  FaStatusSnapshot s = makeFourLevelSnapshot();
  char tiny[8];
  TEST_ASSERT_FALSE(faStatusJsonRender(&s, tiny, sizeof(tiny), true));
  char buf[2048];
  TEST_ASSERT_FALSE(faStatusJsonRender(nullptr, buf, sizeof(buf), false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa_status4_golden);
  RUN_TEST(test_fa_status4_escaped_ssid_golden);
  RUN_TEST(test_fa_status4_escape_helper_and_overflow);
  RUN_TEST(test_fa_status4_public_redacts_network);
  RUN_TEST(test_fa_status4_mqtt_aliases);
  RUN_TEST(test_fa_status4_truncation_and_null);
  return UNITY_END();
}
