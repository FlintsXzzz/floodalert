// Host tests for the pure FLOODALERT rules in firmware/FLOODALERT/logic.h.
// No hardware: these run with `pio test -d tests/native -e native`.
#include <unity.h>
#include <climits>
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

// --- kebijakan keluaran perangkat (M-01) -----------------------------------
void test_fa_output_policy(void) {
  // Normal: kering, tidak alarm, sensor valid -> hijau.
  FaOutputs out = faOutputPolicy(false, false, FA_MODE_AUTO, false);
  TEST_ASSERT_FALSE(out.red);
  TEST_ASSERT_TRUE(out.green);
  TEST_ASSERT_FALSE(out.buzzer);

  // Basah memicu alarm -> merah menyala dan buzzer bising.
  out = faOutputPolicy(true, true, FA_MODE_AUTO, false);
  TEST_ASSERT_TRUE(out.red);
  TEST_ASSERT_FALSE(out.green);
  TEST_ASSERT_TRUE(out.buzzer);

  // Gangguan sensor: alarm tetap menghasilkan keluaran merah + buzzer.
  out = faOutputPolicy(false, true, FA_MODE_AUTO, true);
  TEST_ASSERT_TRUE(out.red);
  TEST_ASSERT_TRUE(out.buzzer);
  TEST_ASSERT_FALSE(out.green);

  // Mode senyap: buzzer mati, tapi LED merah tetap alarm.
  out = faOutputPolicy(false, true, FA_MODE_SILENT, false);
  TEST_ASSERT_TRUE(out.red);
  TEST_ASSERT_FALSE(out.green);
  TEST_ASSERT_FALSE(out.buzzer);

  // Mode uji: buzzer tetap bunyi karena mode bukan SILENT.
  out = faOutputPolicy(false, true, FA_MODE_TEST, false);
  TEST_ASSERT_TRUE(out.red);
  TEST_ASSERT_FALSE(out.green);
  TEST_ASSERT_TRUE(out.buzzer);

  // Basah tanpa alarm: merah mati, hijau tetap ditahan (green-suppressed).
  out = faOutputPolicy(true, false, FA_MODE_AUTO, false);
  TEST_ASSERT_FALSE(out.red);
  TEST_ASSERT_FALSE(out.green);
  TEST_ASSERT_FALSE(out.buzzer);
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
  // Batas atas ADC: nilai di luar 0..4095 tidak boleh diterima.
  TEST_ASSERT_TRUE(faValidThreshold(4095, 3481));   // 15% gap, tepat di batas
  TEST_ASSERT_FALSE(faValidThreshold(4096, 3482));
  TEST_ASSERT_FALSE(faValidThreshold(5000, 4250));  // gap 15% tapi mustahil basah
  // Hubungan on/off dan nilai negatif.
  TEST_ASSERT_FALSE(faValidThreshold(2000, 2000));
  TEST_ASSERT_FALSE(faValidThreshold(2000, 2001));
  TEST_ASSERT_FALSE(faValidThreshold(0, 0));
  TEST_ASSERT_FALSE(faValidThreshold(1000, -1));
}

// --- strict integer parser (konfigurasi) ------------------------------------
void test_fa_parse_strict_int(void) {
  int out = -777;
  TEST_ASSERT_TRUE(faParseStrictInt("2000", &out));
  TEST_ASSERT_EQUAL_INT(2000, out);
  TEST_ASSERT_TRUE(faParseStrictInt("0", &out));
  TEST_ASSERT_EQUAL_INT(0, out);
  TEST_ASSERT_TRUE(faParseStrictInt("-1", &out));
  TEST_ASSERT_EQUAL_INT(-1, out);
  TEST_ASSERT_TRUE(faParseStrictInt("+42", &out));
  TEST_ASSERT_EQUAL_INT(42, out);
  TEST_ASSERT_TRUE(faParseStrictInt("2147483647", &out));
  TEST_ASSERT_EQUAL_INT(INT_MAX, out);
  TEST_ASSERT_TRUE(faParseStrictInt("-2147483648", &out));
  TEST_ASSERT_EQUAL_INT(INT_MIN, out);
  // Penolakan: kosong/null/tanda saja.
  out = -777;
  TEST_ASSERT_FALSE(faParseStrictInt("", &out));
  TEST_ASSERT_FALSE(faParseStrictInt(nullptr, &out));
  TEST_ASSERT_FALSE(faParseStrictInt("-", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("+", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("2000", nullptr));
  TEST_ASSERT_EQUAL_INT(-777, out);
  // Penolakan: sampah di mana pun, spasi, overflow.
  TEST_ASSERT_FALSE(faParseStrictInt("2000junk", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("junk2000", &out));
  TEST_ASSERT_FALSE(faParseStrictInt(" 2000", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("2000 ", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("20 00", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("2.5", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("2147483648", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("-2147483649", &out));
  TEST_ASSERT_FALSE(faParseStrictInt("99999999999999999999999", &out));
  TEST_ASSERT_EQUAL_INT(-777, out);
}

// --- fixed sample window (median-5, hanya saat penuh) ----------------------
void test_fa_sample_window(void) {
  FaSampleWindow w;
  faSampleWindowReset(&w);
  TEST_ASSERT_FALSE(faSampleWindowReady(&w));
  TEST_ASSERT_EQUAL_INT(0, faSampleWindowMedian(&w));
  faSampleWindowPush(&w, 100);
  TEST_ASSERT_FALSE(faSampleWindowReady(&w));
  TEST_ASSERT_EQUAL_INT(0, faSampleWindowMedian(&w));  // buffer belum lengkap
  faSampleWindowPush(&w, 200);
  faSampleWindowPush(&w, 300);
  faSampleWindowPush(&w, 400);
  faSampleWindowPush(&w, 500);
  TEST_ASSERT_TRUE(faSampleWindowReady(&w));
  TEST_ASSERT_EQUAL_INT(300, faSampleWindowMedian(&w));
  // Outlier tunggal tidak menggeser median; clamp tetap berlaku.
  faSampleWindowPush(&w, 9000);
  TEST_ASSERT_EQUAL_INT(400, faSampleWindowMedian(&w));
  // Ring menimpa sampel tertua, bukan menambah ukuran.
  faSampleWindowPush(&w, 0);
  TEST_ASSERT_TRUE(faSampleWindowReady(&w));
  TEST_ASSERT_EQUAL_INT(400, faSampleWindowMedian(&w));
  // Null-safe.
  TEST_ASSERT_FALSE(faSampleWindowReady(nullptr));
  TEST_ASSERT_EQUAL_INT(0, faSampleWindowMedian(nullptr));
}

// --- auth backoff dan kebijakan sandi OTA ---------------------------------
void test_fa_auth_backoff(void) {
  TEST_ASSERT_EQUAL_UINT32(0UL, faAuthBackoffMs(0));
  TEST_ASSERT_EQUAL_UINT32(0UL, faAuthBackoffMs(2));
  TEST_ASSERT_EQUAL_UINT32(1000UL, faAuthBackoffMs(3));
  TEST_ASSERT_EQUAL_UINT32(2000UL, faAuthBackoffMs(4));
  TEST_ASSERT_EQUAL_UINT32(4000UL, faAuthBackoffMs(5));
  TEST_ASSERT_EQUAL_UINT32(32000UL, faAuthBackoffMs(8));
  TEST_ASSERT_EQUAL_UINT32(60000UL, faAuthBackoffMs(9));
  TEST_ASSERT_EQUAL_UINT32(60000UL, faAuthBackoffMs(100));
}

void test_fa_valid_ota_pass(void) {
  TEST_ASSERT_TRUE(faValidOtaPass("Abcdef123456"));   // 3 kelas
  TEST_ASSERT_TRUE(faValidOtaPass("Ci-0ta-Passw0rd!"));
  TEST_ASSERT_FALSE(faValidOtaPass("abcdef123456"));  // 2 kelas
  TEST_ASSERT_FALSE(faValidOtaPass("Abcdef12345"));   // 11 karakter
  TEST_ASSERT_FALSE(faValidOtaPass("aaaaaaaaaaaaaaa"));
  TEST_ASSERT_FALSE(faValidOtaPass(nullptr));
}

// --- delay seconds validation ---------------------------------------------
void test_fa_valid_delay_seconds(void) {
  TEST_ASSERT_TRUE(faValidDelaySeconds(5));
  TEST_ASSERT_TRUE(faValidDelaySeconds(200));
  TEST_ASSERT_FALSE(faValidDelaySeconds(4));
  TEST_ASSERT_FALSE(faValidDelaySeconds(201));
}

// --- auth helpers --------------------------------------------------------
void test_fa_auth_helpers(void) {
  char out[16];
  TEST_ASSERT_TRUE(faFormatMacToken(0xAABBCCDDEEFFULL, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("aabbccddeeff", out);
  TEST_ASSERT_TRUE(faTokenEquals("aabbccddeeff", "aabbccddeeff"));
  TEST_ASSERT_FALSE(faTokenEquals("aabbccddeeff", "aabbccddee00"));
  TEST_ASSERT_FALSE(faTokenEquals(nullptr, "aabbccddeeff"));
  // Empty tokens are never accepted; padded fixed-width compare keeps length
  // differences from being treated as a match.
  TEST_ASSERT_FALSE(faTokenEquals("", ""));
  TEST_ASSERT_FALSE(faTokenEquals("", "abc"));
  TEST_ASSERT_FALSE(faTokenEquals("abc", "abcd"));
  char longA[FA_TOKEN_MAX_LEN + 2];
  char longB[FA_TOKEN_MAX_LEN + 2];
  memset(longA, 'a', sizeof(longA) - 1); longA[sizeof(longA) - 1] = '\0';
  memset(longB, 'a', sizeof(longB) - 1); longB[sizeof(longB) - 1] = '\0';
  TEST_ASSERT_FALSE(faTokenEquals(longA, longB));  // overlong -> reject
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
  // Exactly seven entities, pinned ids and (id, component) pairs; the INA219
  // telemetry ids (power_mw, energy_wh) must not come back.
  size_t count = 0;
  const FaMqttEntity *e = faMqttEntities(&count);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_EQUAL_size_t(7u, count);
  const char *ids[7] = {"alarm", "wet", "sensor_raw", "sensor_v", "led_red", "led_green", "buzzer"};
  const char *components[7] = {"binary_sensor", "binary_sensor", "sensor", "sensor", "binary_sensor", "binary_sensor", "binary_sensor"};
  bool seen[7] = {false};
  for (size_t i = 0; i < count; ++i) {
    TEST_ASSERT_NOT_NULL(e[i].id);
    TEST_ASSERT_NOT_NULL(e[i].component);
    TEST_ASSERT_NOT_NULL(e[i].name);
    TEST_ASSERT_NOT_NULL(e[i].valueTemplate);
    if (strcmp(e[i].component, "binary_sensor") == 0) {
      TEST_ASSERT_NOT_NULL(e[i].payloadOn);
      TEST_ASSERT_NOT_NULL(e[i].payloadOff);
      TEST_ASSERT_EQUAL_STRING("true", e[i].payloadOn);
      TEST_ASSERT_EQUAL_STRING("false", e[i].payloadOff);
    } else {
      TEST_ASSERT_NULL(e[i].payloadOn);
      TEST_ASSERT_NULL(e[i].payloadOff);
    }
    for (int j = 0; j < 7; ++j) {
      if (strcmp(e[i].id, ids[j]) == 0) seen[j] = true;
    }
  }
  for (int j = 0; j < 7; ++j) TEST_ASSERT_TRUE_MESSAGE(seen[j], "missing MQTT entity id");

  // Pinned (id, component) pairs for the seven surviving entities.
  for (int j = 0; j < 7; ++j) {
    bool found = false;
    for (size_t i = 0; i < count; ++i) {
      if (e[i].id && strcmp(e[i].id, ids[j]) == 0) {
        TEST_ASSERT_EQUAL_STRING(components[j], e[i].component);
        found = true;
      }
    }
    TEST_ASSERT_TRUE_MESSAGE(found, ids[j]);
  }

  // No INA219 telemetry id may survive in the catalog.
  for (size_t i = 0; i < count; ++i) {
    TEST_ASSERT_TRUE_MESSAGE(strcmp(e[i].id, "power_mw") != 0, "power_mw must be removed");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(e[i].id, "energy_wh") != 0, "energy_wh must be removed");
  }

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
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_TELE, "ab12cd", "ab12cd", nullptr, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/state", out);
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_LWT, "ab12cd", "ab12cd", nullptr, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/will", out);
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_DISCOVERY, "ab12cd", "alarm", "binary_sensor", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("homeassistant/binary_sensor/ab12cd/alarm/config", out);

  // Retained discovery config builds for an entity; its state topic must equal
  // the topic the device generates (cross-check, no drift).
  char cfg[1024];
  const FaMqttEntity *e0 = faMqttEntities(nullptr);
  const size_t cfgLen = faBuildDiscoveryConfig(&e0[0], "ab12cd", cfg, sizeof(cfg));
  TEST_ASSERT_TRUE(cfgLen > 0);
  TEST_ASSERT_NOT_NULL(strstr(cfg, "payload_on"));
  TEST_ASSERT_NOT_NULL(strstr(cfg, "payload_off"));
  cfg[cfgLen] = '\0';
  TEST_ASSERT_NOT_NULL(strstr(cfg, "\"unique_id\":\"floodalert_ab12cd_alarm\""));
  char stateTopic[128];
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_TELE, "ab12cd", "ab12cd", nullptr, stateTopic, sizeof(stateTopic)));
  TEST_ASSERT_NOT_NULL(strstr(cfg, stateTopic));
  char lwtTopic[128];
  TEST_ASSERT_TRUE(faMqttTopic(FA_MQTT_LWT, "ab12cd", "ab12cd", nullptr, lwtTopic, sizeof(lwtTopic)));
  TEST_ASSERT_EQUAL_STRING("floodalert/ab12cd/will", lwtTopic);
  TEST_ASSERT_NOT_NULL(strstr(cfg, lwtTopic));

  // Sensor numerik tidak membawa payload on/off.
  char cfgSensor[1024];
  size_t sensorRawIdx = 0;
  for (size_t i = 0; i < count; ++i) {
    if (e[i].id && strcmp(e[i].id, "sensor_raw") == 0) sensorRawIdx = i;
  }
  const size_t cfgSensorLen = faBuildDiscoveryConfig(&e[sensorRawIdx], "ab12cd", cfgSensor, sizeof(cfgSensor));
  TEST_ASSERT_TRUE(cfgSensorLen > 0);
  TEST_ASSERT_NULL(strstr(cfgSensor, "payload_on"));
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
  // Explicit invalid ports must be rejected, not replaced by the scheme default.
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:99999", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:65536", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:0", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:000080", "192.168.1.1"));
}

static void test_fa_port_security() {
  unsigned port = 12345;
  TEST_ASSERT_TRUE(faParsePort("80", 2, &port));
  TEST_ASSERT_EQUAL_UINT(80u, port);
  TEST_ASSERT_TRUE(faParsePort("65535", 5, &port));
  TEST_ASSERT_EQUAL_UINT(65535u, port);
  TEST_ASSERT_FALSE(faParsePort("65536", 5, &port));
  TEST_ASSERT_FALSE(faParsePort("99999", 5, &port));
  TEST_ASSERT_FALSE(faParsePort("000080", 6, &port));  // overlong
  TEST_ASSERT_FALSE(faParsePort("12x4", 4, &port));
  TEST_ASSERT_FALSE(faParsePort("", 0, &port));
  TEST_ASSERT_FALSE(faParsePort("0", 1, &port));
  TEST_ASSERT_FALSE(faParsePort(nullptr, 3, &port));
  // Wrapper must fall back on any invalid port.
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber("abc", 3, 80u));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber(nullptr, 0, 80u));
  TEST_ASSERT_EQUAL_UINT(443u, faPortNumber("65536", 5, 443u));
}

static void test_fa_token_and_ap_policy() {
  TEST_ASSERT_TRUE(faValidConfiguredToken("0123456789abcdef0123456789abcdef"));
  TEST_ASSERT_FALSE(faValidConfiguredToken("short"));
  TEST_ASSERT_FALSE(faValidConfiguredToken(""));
  TEST_ASSERT_FALSE(faValidConfiguredToken(nullptr));
  TEST_ASSERT_FALSE(faValidConfiguredToken("0123456789abcdef0123456789abcde!"));
  TEST_ASSERT_TRUE(faValidApPass("Rand0mAP!Pass"));
  TEST_ASSERT_FALSE(faValidApPass("short"));
  TEST_ASSERT_FALSE(faValidApPass("aaaaaaaaaa"));
  TEST_ASSERT_FALSE(faValidApPass(nullptr));
  uint8_t bytes[16];
  for (size_t i = 0; i < sizeof(bytes); ++i) bytes[i] = (uint8_t)i;
  char hex[33];
  TEST_ASSERT_TRUE(faBytesToHex(bytes, sizeof(bytes), hex, sizeof(hex)));
  TEST_ASSERT_EQUAL_STRING("000102030405060708090a0b0c0d0e0f", hex);
  char tiny[4];
  TEST_ASSERT_FALSE(faBytesToHex(bytes, sizeof(bytes), tiny, sizeof(tiny)));
}

static void test_fa_appendf_sentinel() {
  char buf[8];
  // Ambiguous-old behaviour: an empty append must be distinguishable from a
  // truncation error, so the sentinel is not 0.
  TEST_ASSERT_EQUAL_size_t(0u, faAppendf(buf, sizeof(buf), 0, ""));
  TEST_ASSERT_TRUE(faAppendf(buf, sizeof(buf), 0, "toolonger") == FA_APPEND_FAIL);
  TEST_ASSERT_TRUE(faAppendf(nullptr, sizeof(buf), 0, "x") == FA_APPEND_FAIL);
  TEST_ASSERT_EQUAL_size_t(3u, faAppendf(buf, sizeof(buf), 0, "abc"));
  TEST_ASSERT_EQUAL_size_t(5u, faAppendf(buf, sizeof(buf), 3, "de"));
  // sw_version in discovery follows the pinned firmware release.
  size_t count = 0;
  const FaMqttEntity *entities = faMqttEntities(&count);
  char cfg[1024];
  TEST_ASSERT_TRUE(faBuildDiscoveryConfig(&entities[0], "ab12cd", cfg, sizeof(cfg)) > 0);
  TEST_ASSERT_NOT_NULL(strstr(cfg, "\"sw_version\":\"v0.2.0\""));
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

// --- LCD UI: spinner, durasi, dan prioritas state --------------------------
void test_fa_lcd_spinner_frames(void) {
  // Empat frame ASCII berurutan, lalu berulang.
  TEST_ASSERT_EQUAL_INT('|', faLcdSpinnerChar(0));
  TEST_ASSERT_EQUAL_INT('/', faLcdSpinnerChar(FA_LCD_SPINNER_MS));
  TEST_ASSERT_EQUAL_INT('-', faLcdSpinnerChar(FA_LCD_SPINNER_MS * 2));
  TEST_ASSERT_EQUAL_INT('\\', faLcdSpinnerChar(FA_LCD_SPINNER_MS * 3));
  TEST_ASSERT_EQUAL_INT('|', faLcdSpinnerChar(FA_LCD_SPINNER_MS * 4));
  // Frame hanya ASCII dan interval di rentang 120-250 ms.
  TEST_ASSERT_TRUE(FA_LCD_SPINNER_MS >= 120UL && FA_LCD_SPINNER_MS <= 250UL);
  // Rollover-safe: dekat ULONG_MAX tetap menghasilkan salah satu frame.
  const char nearEnd = faLcdSpinnerChar(ULONG_MAX);
  TEST_ASSERT_TRUE(nearEnd == '|' || nearEnd == '/' || nearEnd == '-' || nearEnd == '\\');
  TEST_ASSERT_TRUE(faPadRow("", NULL, 0, 20) == false);
}

void test_fa_lcd_state_priority(void) {
  // Alarm mengalahkan splash, boot, dan layar info apa pun.
  TEST_ASSERT_EQUAL_INT(FA_LCD_ALARM, faLcdChooseState(true, false, false, false, 0));
  TEST_ASSERT_EQUAL_INT(FA_LCD_ALARM, faLcdChooseState(true, true, true, true, 100));
  TEST_ASSERT_EQUAL_INT(FA_LCD_ALARM, faLcdChooseState(true, true, false, true, 9999));

  // Jendela POWER ON 1,0 s, lalu ASCII LOGO sampai total splash 2,0 s.
  TEST_ASSERT_TRUE(FA_LCD_SPLASH_MS >= 1500UL && FA_LCD_SPLASH_MS <= 2000UL);
  TEST_ASSERT_EQUAL_INT(1000UL, FA_LCD_POWER_ON_MS);
  TEST_ASSERT_EQUAL_INT(FA_LCD_SPLASH, faLcdChooseState(false, false, true, true, 0));
  TEST_ASSERT_EQUAL_INT(FA_LCD_SPLASH,
                        faLcdChooseState(false, false, true, true, FA_LCD_POWER_ON_MS - 1));
  TEST_ASSERT_EQUAL_INT(FA_LCD_LOGO,
                        faLcdChooseState(false, false, true, true, FA_LCD_POWER_ON_MS));
  TEST_ASSERT_EQUAL_INT(FA_LCD_LOGO,
                        faLcdChooseState(false, false, true, true, FA_LCD_SPLASH_MS - 1));

  // Setup belum selesai: boot, berapa pun elapsed-nya.
  TEST_ASSERT_EQUAL_INT(FA_LCD_BOOT, faLcdChooseState(false, false, true, false, 9000));
  // Jendela INITIALIZATION setelah splash.
  TEST_ASSERT_EQUAL_INT(FA_LCD_BOOT, faLcdChooseState(false, false, true, true, FA_LCD_SPLASH_MS));
  TEST_ASSERT_EQUAL_INT(FA_LCD_BOOT,
                        faLcdChooseState(false, false, true, true, FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS - 1));

  const unsigned long afterBoot = FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS;
  const unsigned long afterDiag = afterBoot + FA_LCD_DIAG_MS;
  const unsigned long afterReady = afterDiag + FA_LCD_READY_MS;

  // Sampel belum cukup -> SENSOR_INIT, bahkan saat sensor sedang fault.
  TEST_ASSERT_EQUAL_INT(FA_LCD_SENSOR_INIT, faLcdChooseState(false, true, false, true, afterBoot));
  // Fault mengalahkan diagnostik, siap, dan monitor.
  TEST_ASSERT_EQUAL_INT(FA_LCD_SENSOR_FAULT, faLcdChooseState(false, true, true, true, afterBoot));
  TEST_ASSERT_EQUAL_INT(FA_LCD_SENSOR_FAULT, faLcdChooseState(false, true, true, true, afterReady));

  TEST_ASSERT_EQUAL_INT(FA_LCD_DIAGNOSTIC, faLcdChooseState(false, false, true, true, afterBoot));
  TEST_ASSERT_EQUAL_INT(FA_LCD_DIAGNOSTIC, faLcdChooseState(false, false, true, true, afterDiag - 1));
  TEST_ASSERT_EQUAL_INT(FA_LCD_READY, faLcdChooseState(false, false, true, true, afterDiag));
  TEST_ASSERT_EQUAL_INT(FA_LCD_READY, faLcdChooseState(false, false, true, true, afterReady - 1));
  TEST_ASSERT_EQUAL_INT(FA_LCD_MONITOR, faLcdChooseState(false, false, true, true, afterReady));
  // Rollover-safe: elapsed maksimum tidak menghasilkan state tak dikenal.
  TEST_ASSERT_EQUAL_INT(FA_LCD_MONITOR, faLcdChooseState(false, false, true, true, ULONG_MAX));
}

void test_fa_lcd_state_keys(void) {
  TEST_ASSERT_EQUAL_STRING("power_on", faLcdStateKey(FA_LCD_SPLASH));
  TEST_ASSERT_EQUAL_STRING("logo", faLcdStateKey(FA_LCD_LOGO));
  TEST_ASSERT_EQUAL_STRING("initialization", faLcdStateKey(FA_LCD_BOOT));
  TEST_ASSERT_EQUAL_STRING("hardware_check", faLcdStateKey(FA_LCD_DIAGNOSTIC));
  TEST_ASSERT_EQUAL_STRING("sensor_init", faLcdStateKey(FA_LCD_SENSOR_INIT));
  TEST_ASSERT_EQUAL_STRING("ready", faLcdStateKey(FA_LCD_READY));
  TEST_ASSERT_EQUAL_STRING("monitor", faLcdStateKey(FA_LCD_MONITOR));
  TEST_ASSERT_EQUAL_STRING("alarm", faLcdStateKey(FA_LCD_ALARM));
  TEST_ASSERT_EQUAL_STRING("sensor_fault", faLcdStateKey(FA_LCD_SENSOR_FAULT));
}

void test_fa_lcd_ascii_art_geometry(void) {
  // Delapan varian seni ASCII: Tiap baris tepat 20 karakter printable.
  for (int art = FA_ART_WORDMARK; art <= FA_ART_EMERGENCY; ++art) {
    for (unsigned char frame = 0; frame < 2; ++frame) {
      for (unsigned char row = 0; row < 4; ++row) {
        const char *s = faLcdArtRow((FaLcdArt)art, frame, row);
        TEST_ASSERT_EQUAL_INT(20, strlen(s));
        for (size_t i = 0; i < strlen(s); ++i) {
          TEST_ASSERT_TRUE((unsigned char)s[i] >= 0x20 && (unsigned char)s[i] <= 0x7E);
        }
      }
    }
  }
  // Wordmark memakai huruf ASCII, bukan Unicode/box-drawing.
  TEST_ASSERT_NOT_NULL(strstr(faLcdArtRow(FA_ART_WORDMARK, 0, 0), "____"));
  TEST_ASSERT_NOT_NULL(strstr(faLcdArtRow(FA_ART_WORDMARK, 0, 1), "/"));
  // Baris di luar 0..3 tidak menghasilkan data.
  TEST_ASSERT_EQUAL_INT(0, strlen(faLcdArtRow(FA_ART_WORDMARK, 0, 4)));
}

void test_fa_lcd_progress_uses_real_steps(void) {
  char bar[21];
  memset(bar, 0, sizeof(bar));
  faLcdProgressBar(bar, sizeof(bar), 0);
  TEST_ASSERT_EQUAL_STRING("[..................]", bar);
  faLcdProgressBar(bar, sizeof(bar), 4);
  TEST_ASSERT_EQUAL_STRING("[####..............]", bar);
  TEST_ASSERT_EQUAL_INT(20, strlen(bar));
  // Lebih dari 18 langkah dibatasi agar tidak menimpa kurung tutup.
  faLcdProgressBar(bar, sizeof(bar), 99);
  TEST_ASSERT_EQUAL_STRING("[##################]", bar);
  TEST_ASSERT_EQUAL_INT(20, strlen(bar));
  // Buffer terlalu kecil dibiarkan apa adanya (tidak ada overflow).
  char small[5] = "xxxx";
  faLcdProgressBar(small, sizeof(small), 4);
  TEST_ASSERT_EQUAL_STRING("xxxx", small);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa_clamp_adc);
  RUN_TEST(test_fa_median5);
  RUN_TEST(test_fa_adc_to_volts);
  RUN_TEST(test_fa_adc_to_volts_calibrated);
  RUN_TEST(test_fa_sensor_valid);
  RUN_TEST(test_fa_output_policy);
  RUN_TEST(test_fa_apply_sensor_polarity);
  RUN_TEST(test_fa_wet_decision_hysteresis);
  RUN_TEST(test_fa_valid_threshold);
  RUN_TEST(test_fa_parse_strict_int);
  RUN_TEST(test_fa_sample_window);
  RUN_TEST(test_fa_auth_backoff);
  RUN_TEST(test_fa_valid_ota_pass);
  RUN_TEST(test_fa_valid_delay_seconds);
  RUN_TEST(test_fa_auth_helpers);
  RUN_TEST(test_fa_mode_helpers);
  RUN_TEST(test_fa_mqtt_contract);
  RUN_TEST(test_fa_origin_allowed);
  RUN_TEST(test_fa_port_security);
  RUN_TEST(test_fa_token_and_ap_policy);
  RUN_TEST(test_fa_appendf_sentinel);
  RUN_TEST(test_fa_pad_row);
  RUN_TEST(test_fa_lcd_spinner_frames);
  RUN_TEST(test_fa_lcd_state_priority);
  RUN_TEST(test_fa_lcd_state_keys);
  RUN_TEST(test_fa_lcd_ascii_art_geometry);
  RUN_TEST(test_fa_lcd_progress_uses_real_steps);
  return UNITY_END();
}
