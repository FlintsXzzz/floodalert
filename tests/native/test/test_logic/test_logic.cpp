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

// --- transisi gangguan sensor murni (tanpa memori) --------------------------
void test_fa_next_sensor_state(void) {
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_FAULT, faNextSensorState(FA_SENSOR_VALID, 0));
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_VALID, faNextSensorState(FA_SENSOR_FAULT, 100));
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_FAULT, faNextSensorState(FA_SENSOR_VALID, FA_ADC_MAX));
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_FAULT, faNextSensorState(FA_SENSOR_VALID, -5));
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_FAULT, faNextSensorState(FA_SENSOR_FAULT, 5000));
  TEST_ASSERT_EQUAL_INT(FA_SENSOR_VALID, faNextSensorState(FA_SENSOR_FAULT, 9));
  TEST_ASSERT_EQUAL_STRING("valid", faSensorStateKey(FA_SENSOR_VALID));
  TEST_ASSERT_EQUAL_STRING("fault", faSensorStateKey(FA_SENSOR_FAULT));
}

// --- transisi tahan alarm murni ---------------------------------------------
void test_fa_next_alarm(void) {
  FaAlarmStateData d = {FA_ALARM_IDLE, 0UL};
  FaAlarmStateData n = faNextAlarm(d, true, FA_MODE_AUTO, 10UL, 1000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_ACTIVE, n.state);
  TEST_ASSERT_EQUAL_UINT32(1000UL, n.lastWetMs);

  n = faNextAlarm(d, false, FA_MODE_AUTO, 10UL, 1000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_IDLE, n.state);

  FaAlarmStateData active = {FA_ALARM_ACTIVE, 1000UL};
  n = faNextAlarm(active, false, FA_MODE_AUTO, 10UL, 5000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_HOLD, n.state);
  TEST_ASSERT_EQUAL_UINT32(1000UL, n.lastWetMs);

  n = faNextAlarm(active, false, FA_MODE_AUTO, 10UL, 11000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_IDLE, n.state);

  FaAlarmStateData hold = {FA_ALARM_HOLD, 1000UL};
  n = faNextAlarm(hold, true, FA_MODE_AUTO, 10UL, 6000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_ACTIVE, n.state);
  TEST_ASSERT_EQUAL_UINT32(6000UL, n.lastWetMs);

  n = faNextAlarm(d, false, FA_MODE_TEST, 10UL, 1000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_ACTIVE, n.state);

  // SILENT tidak menghapus alarm yang sedang ditahan (buzzer saja yang mati).
  n = faNextAlarm(active, false, FA_MODE_SILENT, 10UL, 5000UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_HOLD, n.state);

  // Rollover millis 32-bit: baru 32 ms sejak basah terakhir -> tetap hold,
  // tepat 1000 ms sesudah wrap -> idle.
  FaAlarmStateData nearWrap = {FA_ALARM_ACTIVE, 0xFFFFFFF0UL};
  n = faNextAlarm(nearWrap, false, FA_MODE_AUTO, 1UL, 0x10UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_HOLD, n.state);
  n = faNextAlarm(nearWrap, false, FA_MODE_AUTO, 1UL, 984UL);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_IDLE, n.state);

  TEST_ASSERT_EQUAL_STRING("idle", faAlarmStateKey(FA_ALARM_IDLE));
  TEST_ASSERT_EQUAL_STRING("active", faAlarmStateKey(FA_ALARM_ACTIVE));
  TEST_ASSERT_EQUAL_STRING("hold", faAlarmStateKey(FA_ALARM_HOLD));
}

// --- komposisi sampleSensor: rail x status alarm x mode -----------------------
struct FaCompositeResult {
  bool fault;
  bool wet;
  FaAlarmStateData alarm;
  FaOutputs out;
};

static FaCompositeResult faCompositeStep(int raw, bool wasFault, bool wasWet,
                                         FaAlarmStateData alarm, int mode,
                                         unsigned long delayS,
                                         unsigned long nowMs) {
  FaCompositeResult r;
  r.fault = faNextSensorState(wasFault ? FA_SENSOR_FAULT : FA_SENSOR_VALID, raw) ==
            FA_SENSOR_FAULT;
  r.wet = faWetDecision(raw, 2500, 2100, wasWet);
  r.alarm = faNextAlarm(alarm, r.wet, mode, delayS, nowMs);
  const bool alarmOn = r.alarm.state != FA_ALARM_IDLE;
  r.out = faOutputPolicy(r.wet, alarmOn, mode, r.fault);
  return r;
}

void test_fa_sensor_alarm_composite(void) {
  const FaAlarmStateData idle = {FA_ALARM_IDLE, 0UL};
  const FaAlarmStateData held = {FA_ALARM_HOLD, 1000UL};

  // Rail bawah (0), idle: fault terlihat, tidak ada alarm palsu, hijau mati.
  FaCompositeResult r = faCompositeStep(0, false, false, idle, FA_MODE_AUTO, 10UL, 5000UL);
  TEST_ASSERT_TRUE(r.fault);
  TEST_ASSERT_FALSE(r.wet);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_IDLE, r.alarm.state);
  TEST_ASSERT_FALSE(r.out.red);
  TEST_ASSERT_FALSE(r.out.green);
  TEST_ASSERT_FALSE(r.out.buzzer);

  // Rail bawah (0) saat alarm tertahan: fault tidak menghapus alarm tertahan.
  r = faCompositeStep(0, false, true, held, FA_MODE_AUTO, 10UL, 5000UL);
  TEST_ASSERT_TRUE(r.fault);
  TEST_ASSERT_FALSE(r.wet);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_HOLD, r.alarm.state);
  TEST_ASSERT_TRUE(r.out.red);
  TEST_ASSERT_FALSE(r.out.green);
  TEST_ASSERT_TRUE(r.out.buzzer);

  // Rail atas jenuh (4095), idle: tetap bahaya lewat wet, hijau ditekan fault.
  r = faCompositeStep(4095, false, false, idle, FA_MODE_AUTO, 10UL, 5000UL);
  TEST_ASSERT_TRUE(r.fault);
  TEST_ASSERT_TRUE(r.wet);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_ACTIVE, r.alarm.state);
  TEST_ASSERT_TRUE(r.out.red);
  TEST_ASSERT_FALSE(r.out.green);
  TEST_ASSERT_TRUE(r.out.buzzer);

  // Rail atas + SILENT: merah tetap, buzzer mati oleh mode (bukan oleh fault).
  r = faCompositeStep(4095, true, true, held, FA_MODE_SILENT, 10UL, 5000UL);
  TEST_ASSERT_TRUE(r.fault);
  TEST_ASSERT_TRUE(r.wet);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_ACTIVE, r.alarm.state);
  TEST_ASSERT_TRUE(r.out.red);
  TEST_ASSERT_FALSE(r.out.green);
  TEST_ASSERT_FALSE(r.out.buzzer);

  // Kontrol valid: bacaan tengah, kering, idle -> hijau menyala.
  r = faCompositeStep(100, false, false, idle, FA_MODE_AUTO, 10UL, 5000UL);
  TEST_ASSERT_FALSE(r.fault);
  TEST_ASSERT_FALSE(r.wet);
  TEST_ASSERT_EQUAL_INT(FA_ALARM_IDLE, r.alarm.state);
  TEST_ASSERT_FALSE(r.out.red);
  TEST_ASSERT_TRUE(r.out.green);
  TEST_ASSERT_FALSE(r.out.buzzer);
}

// --- transisi jaringan murni -------------------------------------------------
void test_fa_next_net_state(void) {
  TEST_ASSERT_EQUAL_INT(FA_NET_STA, faNextNetState(FA_NET_CONNECTING, true, false));
  TEST_ASSERT_EQUAL_INT(FA_NET_AP, faNextNetState(FA_NET_CONNECTING, false, true));
  TEST_ASSERT_EQUAL_INT(FA_NET_CONNECTING, faNextNetState(FA_NET_CONNECTING, false, false));
  TEST_ASSERT_EQUAL_INT(FA_NET_STA, faNextNetState(FA_NET_STA, false, true));
  TEST_ASSERT_EQUAL_INT(FA_NET_AP, faNextNetState(FA_NET_AP, true, false));
  TEST_ASSERT_EQUAL_INT(FA_NET_STA, faNextNetState(FA_NET_CONNECTING, true, true));
  TEST_ASSERT_EQUAL_STRING("connecting", faNetStateKey(FA_NET_CONNECTING));
  TEST_ASSERT_EQUAL_STRING("sta", faNetStateKey(FA_NET_STA));
  TEST_ASSERT_EQUAL_STRING("ap", faNetStateKey(FA_NET_AP));
}

// --- transisi persistensi murni ----------------------------------------------
void test_fa_next_persist(void) {
  FaPersistStateData clean = {FA_PERSIST_CLEAN, false, false, false, false, 1000UL};
  FaPersistStateData n = faNextPersist(clean, false, false, false, false, 2000UL, 60000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_CLEAN, n.state);
  TEST_ASSERT_EQUAL_UINT32(1000UL, n.lastSavedMs);

  n = faNextPersist(clean, true, false, false, false, 2000UL, 60000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_DIRTY, n.state);
  TEST_ASSERT_TRUE(n.dirtyOn);
  TEST_ASSERT_FALSE(n.dirtyOff);
  TEST_ASSERT_FALSE(n.dirtyDelay);
  TEST_ASSERT_FALSE(n.dirtyMode);

  // Kotor belum jatuh tempo -> tetap dirty.
  n = faNextPersist(n, true, true, false, false, 3000UL, 60000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_DIRTY, n.state);
  TEST_ASSERT_TRUE(n.dirtyOn);
  TEST_ASSERT_TRUE(n.dirtyOff);

  // Jatuh tempo -> saving, epoch simpan dicatat, flag kotor dibersihkan.
  n = faNextPersist(n, true, true, false, false, 61000UL, 60000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_SAVING, n.state);
  TEST_ASSERT_EQUAL_UINT32(61000UL, n.lastSavedMs);
  TEST_ASSERT_FALSE(n.dirtyOn);
  TEST_ASSERT_FALSE(n.dirtyOff);

  // Sesudah simpan, tanpa perubahan baru -> clean.
  n = faNextPersist(n, false, false, false, false, 62000UL, 60000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_CLEAN, n.state);

  // Rollover 32-bit: 32 ms sesudah epoch dekat wrap -> dirty, bukan saving.
  FaPersistStateData nearWrap = {FA_PERSIST_CLEAN, false, false, false, false, 0xFFFFFFF0UL};
  n = faNextPersist(nearWrap, false, false, false, true, 0x10UL, 1000UL);
  TEST_ASSERT_EQUAL_INT(FA_PERSIST_DIRTY, n.state);
  TEST_ASSERT_TRUE(n.dirtyMode);

  TEST_ASSERT_EQUAL_STRING("clean", faPersistStateKey(FA_PERSIST_CLEAN));
  TEST_ASSERT_EQUAL_STRING("dirty", faPersistStateKey(FA_PERSIST_DIRTY));
  TEST_ASSERT_EQUAL_STRING("saving", faPersistStateKey(FA_PERSIST_SAVING));
}

// --- transisi auth backoff murni ---------------------------------------------
// Kegagalan dicatat pemanggil lewat blockedUntilMs di masa depan (hasil
// faAuthBackoffMs); fungsi murni hanya memproyeksikan open/blocked.
void test_fa_next_auth_state(void) {
  TEST_ASSERT_EQUAL_INT(FA_AUTH_BLOCKED,
                        faNextAuthState(FA_AUTH_OPEN, false, 1000UL, 2000UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_BLOCKED,
                        faNextAuthState(FA_AUTH_BLOCKED, false, 1000UL, 2000UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_OPEN,
                        faNextAuthState(FA_AUTH_BLOCKED, false, 2000UL, 2000UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_OPEN,
                        faNextAuthState(FA_AUTH_BLOCKED, false, 3000UL, 2000UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_OPEN,
                        faNextAuthState(FA_AUTH_BLOCKED, true, 1000UL, 2000UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_OPEN,
                        faNextAuthState(FA_AUTH_OPEN, false, 1000UL, 0UL));
  // Rollover 32-bit: sebelum deadline -> blocked; sesudah wrap -> open.
  TEST_ASSERT_EQUAL_INT(FA_AUTH_BLOCKED,
                        faNextAuthState(FA_AUTH_BLOCKED, false, 0xFFFFFF00UL, 0xFFFFFFF0UL));
  TEST_ASSERT_EQUAL_INT(FA_AUTH_OPEN,
                        faNextAuthState(FA_AUTH_BLOCKED, false, 0x10UL, 0xFFFFFFF0UL));
  TEST_ASSERT_EQUAL_STRING("open", faAuthStateKey(FA_AUTH_OPEN));
  TEST_ASSERT_EQUAL_STRING("blocked", faAuthStateKey(FA_AUTH_BLOCKED));
}

// --- transisi sesi OTA B-lite -------------------------------------------------
void test_fa_next_ota_state(void) {
  // !enabled selalu disabled, event apa pun diabaikan.
  TEST_ASSERT_EQUAL_INT(FA_OTA_DISABLED,
                        faNextOtaState(FA_OTA_IN_PROGRESS, false, true, false, true));
  // disabled + enabled -> idle
  TEST_ASSERT_EQUAL_INT(FA_OTA_IDLE,
                        faNextOtaState(FA_OTA_DISABLED, true, false, false, false));
  // idle + start -> in_progress; tanpa event tetap in_progress
  TEST_ASSERT_EQUAL_INT(FA_OTA_IN_PROGRESS,
                        faNextOtaState(FA_OTA_IDLE, true, true, false, false));
  TEST_ASSERT_EQUAL_INT(FA_OTA_IN_PROGRESS,
                        faNextOtaState(FA_OTA_IN_PROGRESS, true, false, false, false));
  // in_progress + end -> idle
  TEST_ASSERT_EQUAL_INT(FA_OTA_IDLE,
                        faNextOtaState(FA_OTA_IN_PROGRESS, true, false, true, false));
  // start+end dalam satu konsumsi (update selesai di antara dua loop) -> idle
  TEST_ASSERT_EQUAL_INT(FA_OTA_IDLE,
                        faNextOtaState(FA_OTA_IDLE, true, true, true, false));
  // error dari idle maupun in_progress -> error, dan terkunci tanpa event
  TEST_ASSERT_EQUAL_INT(FA_OTA_ERROR,
                        faNextOtaState(FA_OTA_IDLE, true, false, false, true));
  TEST_ASSERT_EQUAL_INT(FA_OTA_ERROR,
                        faNextOtaState(FA_OTA_IN_PROGRESS, true, false, false, true));
  TEST_ASSERT_EQUAL_INT(FA_OTA_ERROR,
                        faNextOtaState(FA_OTA_ERROR, true, false, false, false));
  // error + start (percobaan baru) -> in_progress
  TEST_ASSERT_EQUAL_INT(FA_OTA_IN_PROGRESS,
                        faNextOtaState(FA_OTA_ERROR, true, true, false, false));
  TEST_ASSERT_EQUAL_STRING("disabled", faOtaStateKey(FA_OTA_DISABLED));
  TEST_ASSERT_EQUAL_STRING("idle", faOtaStateKey(FA_OTA_IDLE));
  TEST_ASSERT_EQUAL_STRING("in_progress", faOtaStateKey(FA_OTA_IN_PROGRESS));
  TEST_ASSERT_EQUAL_STRING("error", faOtaStateKey(FA_OTA_ERROR));
}

// --- transisi sesi MQTT murni --------------------------------------------------
void test_fa_next_mqtt_state(void) {
  TEST_ASSERT_EQUAL_INT(FA_MQTT_OFF,
                        faNextMqttState(FA_MQTT_OFF, false, false, false, true));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_OFF,
                        faNextMqttState(FA_MQTT_CONNECTED, true, false, true, true));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_CONNECT,
                        faNextMqttState(FA_MQTT_OFF, true, true, false, true));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_BACKOFF,
                        faNextMqttState(FA_MQTT_BACKOFF, true, true, false, false));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_CONNECT,
                        faNextMqttState(FA_MQTT_BACKOFF, true, true, false, true));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_CONNECTED,
                        faNextMqttState(FA_MQTT_CONNECT, true, true, true, false));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_BACKOFF,
                        faNextMqttState(FA_MQTT_CONNECTED, true, true, false, false));
  TEST_ASSERT_EQUAL_INT(FA_MQTT_CONNECT,
                        faNextMqttState(FA_MQTT_CONNECTED, true, true, false, true));
  TEST_ASSERT_EQUAL_STRING("off", faMqttStateKey(FA_MQTT_OFF));
  TEST_ASSERT_EQUAL_STRING("backoff", faMqttStateKey(FA_MQTT_BACKOFF));
  TEST_ASSERT_EQUAL_STRING("connect", faMqttStateKey(FA_MQTT_CONNECT));
  TEST_ASSERT_EQUAL_STRING("connected", faMqttStateKey(FA_MQTT_CONNECTED));
}

// --- kunci state observability: default aman + ASCII stabil -------------------
void test_fa_state_keys_safe_defaults(void) {
  TEST_ASSERT_EQUAL_STRING("fault", faSensorStateKey((FaSensorState)99));
  TEST_ASSERT_EQUAL_STRING("idle", faAlarmStateKey((FaAlarmState)99));
  TEST_ASSERT_EQUAL_STRING("connecting", faNetStateKey((FaNetState)99));
  TEST_ASSERT_EQUAL_STRING("clean", faPersistStateKey((FaPersistState)99));
  TEST_ASSERT_EQUAL_STRING("blocked", faAuthStateKey((FaAuthState)99));
  TEST_ASSERT_EQUAL_STRING("disabled", faOtaStateKey((FaOtaState)99));
  TEST_ASSERT_EQUAL_STRING("off", faMqttStateKey((FaMqttState)99));
  TEST_ASSERT_EQUAL_STRING("monitor", faLcdStateKey((FaLcdState)99));
  TEST_ASSERT_EQUAL_STRING("auto", faModeKeyFor(99));

  const char *keys[] = {
      faSensorStateKey(FA_SENSOR_VALID), faSensorStateKey(FA_SENSOR_FAULT),
      faAlarmStateKey(FA_ALARM_IDLE), faAlarmStateKey(FA_ALARM_ACTIVE),
      faAlarmStateKey(FA_ALARM_HOLD), faNetStateKey(FA_NET_CONNECTING),
      faNetStateKey(FA_NET_STA), faNetStateKey(FA_NET_AP),
      faPersistStateKey(FA_PERSIST_CLEAN), faPersistStateKey(FA_PERSIST_DIRTY),
      faPersistStateKey(FA_PERSIST_SAVING), faAuthStateKey(FA_AUTH_OPEN),
      faAuthStateKey(FA_AUTH_BLOCKED), faOtaStateKey(FA_OTA_DISABLED),
      faOtaStateKey(FA_OTA_IDLE), faOtaStateKey(FA_OTA_IN_PROGRESS),
      faOtaStateKey(FA_OTA_ERROR), faMqttStateKey(FA_MQTT_OFF),
      faMqttStateKey(FA_MQTT_BACKOFF), faMqttStateKey(FA_MQTT_CONNECT),
      faMqttStateKey(FA_MQTT_CONNECTED), faLcdStateKey(FA_LCD_MONITOR),
      faModeKeyFor(FA_MODE_AUTO)};
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    TEST_ASSERT_NOT_NULL(keys[i]);
    TEST_ASSERT_TRUE(keys[i][0] != '\0');
    for (const char *p = keys[i]; *p; ++p) {
      TEST_ASSERT_TRUE((*p >= 0x20 && *p <= 0x7E));
    }
    TEST_ASSERT_NULL(strstr(keys[i], "password"));
    TEST_ASSERT_NULL(strstr(keys[i], "token"));
    TEST_ASSERT_NULL(strstr(keys[i], "Origin"));
  }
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

  // Gangguan sensor tanpa alarm: merah/buzzer tidak berubah, hijau ditekan.
  out = faOutputPolicy(false, false, FA_MODE_AUTO, true);
  TEST_ASSERT_FALSE(out.red);
  TEST_ASSERT_FALSE(out.green);
  TEST_ASSERT_FALSE(out.buzzer);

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
  TEST_ASSERT_FALSE(faValidOtaPass("Ab1xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"));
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
  // Kunci lain (termasuk yang panjangnya sama tetapi beda isi) dilewati;
  // pencarian lanjut ke cookie berikutnya, bukan berhenti/menyesatkan.
  TEST_ASSERT_TRUE(faFindCookieValue("other=zz; floodalert_auth=aabbcc", "floodalert_auth", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("aabbcc", out);
  TEST_ASSERT_TRUE(faFindCookieValue("floodalert_autx=zz; floodalert_auth=aabbcc", "floodalert_auth", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("aabbcc", out);
  TEST_ASSERT_FALSE(faFindCookieValue("other=zz; another=yy", "floodalert_auth", out, sizeof(out)));
  TEST_ASSERT_FALSE(faFindCookieValue("floodalert_auth=aabbcc", "", out, sizeof(out)));
  TEST_ASSERT_FALSE(faFindCookieValue(nullptr, "floodalert_auth", out, sizeof(out)));
  TEST_ASSERT_FALSE(faFindCookieValue("floodalert_auth=aabbcc", "floodalert_auth", nullptr, sizeof(out)));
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

void test_fa_mode_cycle_wraps(void) {
  // Full cycle AUTO -> SILENT -> TEST -> AUTO (the existing test pins only
  // the last hop).
  TEST_ASSERT_EQUAL_INT(FA_MODE_SILENT, faCycleModeValue(FA_MODE_AUTO));
  TEST_ASSERT_EQUAL_INT(FA_MODE_TEST, faCycleModeValue(FA_MODE_SILENT));
  TEST_ASSERT_EQUAL_INT(FA_MODE_AUTO, faCycleModeValue(FA_MODE_TEST));
}

// --- MQTT helpers that were only exercised indirectly ----------------------
void test_fa_mqtt_pure_helpers(void) {
  TEST_ASSERT_FALSE(faMqttConfigured(nullptr));
  TEST_ASSERT_FALSE(faMqttConfigured(""));
  TEST_ASSERT_FALSE(faMqttConfigured(FA_BROKER_PLACEHOLDER));
  TEST_ASSERT_TRUE(faMqttConfigured("192.0.2.10"));

  char id[8];
  memset(id, 'x', sizeof(id));
  faMqttDeviceId(0xAABBCCDDEEFFULL, id, sizeof(id));
  TEST_ASSERT_EQUAL_STRING("ddeeff", id);  // low 24 bits, lowercase hex
  char tiny[6];
  memset(tiny, 'x', sizeof(tiny));
  faMqttDeviceId(0xAABBCCDDEEFFULL, tiny, sizeof(tiny));
  TEST_ASSERT_EQUAL_CHAR('x', tiny[0]);  // too small: no partial write
  faMqttDeviceId(0xAABBCCDDEEFFULL, nullptr, sizeof(id));  // NULL-safe

  TEST_ASSERT_TRUE(faMqttShouldAttempt(100, 50, 50));   // exactly at the window
  TEST_ASSERT_FALSE(faMqttShouldAttempt(100, 50, 51));  // one ms early
  // uint32_t subtraction: rollover must not look like a huge wait.
  // 10 - 0xFFFFFFF0 wraps to 26 ms elapsed.
  TEST_ASSERT_TRUE(faMqttShouldAttempt(10, 0xFFFFFFF0u, 26u));
  TEST_ASSERT_FALSE(faMqttShouldAttempt(10, 0xFFFFFFF0u, 27u));
}

// --- origin authority helpers (previously only via faOriginAllowed) -------
void test_fa_authority_helpers(void) {
  TEST_ASSERT_TRUE(faAuthorityEqual("Host", 4, "host", 4));   // case-insensitive
  TEST_ASSERT_FALSE(faAuthorityEqual("host", 4, "hous", 4));
  TEST_ASSERT_FALSE(faAuthorityEqual("host", 4, "hosts", 5));
  TEST_ASSERT_FALSE(faAuthorityEqual(nullptr, 0, "host", 4));

  const char *host = nullptr;
  const char *port = nullptr;
  size_t hostLen = 0;
  size_t portLen = 0;
  TEST_ASSERT_TRUE(faSplitAuthority("example.test", 12, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_EQUAL_INT(12, (int)hostLen);
  TEST_ASSERT_EQUAL_INT(0, (int)portLen);
  TEST_ASSERT_NULL(port);
  TEST_ASSERT_TRUE(faSplitAuthority("example.test:8080", 17, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_EQUAL_INT(12, (int)hostLen);
  TEST_ASSERT_EQUAL_INT(4, (int)portLen);
  // userinfo, multiple colons, empty host/port and non-numeric ports rejected.
  TEST_ASSERT_FALSE(faSplitAuthority("user@host", 9, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_FALSE(faSplitAuthority("a:b:c", 5, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_FALSE(faSplitAuthority(":80", 3, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_FALSE(faSplitAuthority("host:", 5, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_FALSE(faSplitAuthority("host:8a", 7, &host, &hostLen, &port, &portLen));
  TEST_ASSERT_FALSE(faSplitAuthority(nullptr, 0, &host, &hostLen, &port, &portLen));

  // Compatibility wrapper: invalid or absent port falls back, never 0.
  TEST_ASSERT_EQUAL_UINT(8080u, faPortNumber("8080", 4, 80u));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber("0", 1, 80u));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber("70000", 5, 80u));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber(nullptr, 0, 80u));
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

  // Kind topik tak dikenal ditolak, bukan diam-diam menjadi topik state.
  TEST_ASSERT_FALSE(faMqttTopic((FaMqttTopicKind)99, "ab12cd", "alarm", "binary_sensor", out, sizeof(out)));

  // Buffer yang muat sampai sebelum unit_of_measurement tetapi terpotong
  // di tengah field unit harus gagal total (0), bukan panjang parsial.
  size_t sensorVIdx = 0;
  for (size_t i = 0; i < count; ++i) {
    if (e[i].id && strcmp(e[i].id, "sensor_v") == 0) sensorVIdx = i;
  }
  FaMqttEntity noUnit = e[sensorVIdx];
  noUnit.unit = nullptr;
  char cfgNoUnit[1024];
  const size_t lenNoUnit = faBuildDiscoveryConfig(&noUnit, "ab12cd", cfgNoUnit, sizeof(cfgNoUnit));
  TEST_ASSERT_TRUE(lenNoUnit > 0);
  TEST_ASSERT_NOT_NULL(strstr(cfgNoUnit, "sensor_v"));
  char cfgTrunc[1024];
  TEST_ASSERT_EQUAL_size_t(0u, faBuildDiscoveryConfig(&e[sensorVIdx], "ab12cd", cfgTrunc, lenNoUnit + 1));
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
  // Origin hanya scheme+authority: query/fragment dan port ganda ditolak.
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1?mode=test", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1#frag", "192.168.1.1"));
  TEST_ASSERT_FALSE(faOriginAllowed("http://192.168.1.1:80:90", "192.168.1.1"));
}

static void test_fa_enroll_body_only() {
  // Badan POST sah: tepat satu argumen "plain", tanpa "t".
  TEST_ASSERT_TRUE(faEnrollBodyOnly(true, true, false, 1, true, true));
  // ?plain= tanpa badan ditolak.
  TEST_ASSERT_FALSE(faEnrollBodyOnly(true, true, false, 1, true, false));
  // Query plain + badan plain = dua argumen: ditolak (query dibaca lebih dulu).
  TEST_ASSERT_FALSE(faEnrollBodyOnly(true, true, false, 2, true, true));
  // Field form "t" ditolak.
  TEST_ASSERT_FALSE(faEnrollBodyOnly(true, true, true, 1, true, true));
  // Bukan POST.
  TEST_ASSERT_FALSE(faEnrollBodyOnly(false, true, false, 1, true, true));
  // Argumen pertama bukan "plain".
  TEST_ASSERT_FALSE(faEnrollBodyOnly(true, true, false, 1, false, true));
  // Tanpa argumen plain.
  TEST_ASSERT_FALSE(faEnrollBodyOnly(true, false, false, 0, false, true));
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
  TEST_ASSERT_FALSE(faParsePort("80", 2, nullptr));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber("abc", 3, 80u));
  TEST_ASSERT_EQUAL_UINT(80u, faPortNumber(nullptr, 0, 80u));
  TEST_ASSERT_EQUAL_UINT(443u, faPortNumber("65536", 5, 443u));
  TEST_ASSERT_EQUAL_UINT(8080u, faPortNumber("8080", 4, 80u));
}

static void test_fa_token_and_ap_policy() {
  TEST_ASSERT_TRUE(faValidConfiguredToken("0123456789abcdef0123456789abcdef"));
  TEST_ASSERT_FALSE(faValidConfiguredToken("short"));
  TEST_ASSERT_FALSE(faValidConfiguredToken(""));
  TEST_ASSERT_FALSE(faValidConfiguredToken(nullptr));
  TEST_ASSERT_FALSE(faValidConfiguredToken("0123456789abcdef0123456789abcde!"));
  // '_' '-' '.' adalah karakter cookie-safe yang diizinkan (>=32 karakter).
  TEST_ASSERT_TRUE(faValidConfiguredToken("abcd_efgh-ijkl.mnopqrstuvwxYZ0123456789"));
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
  TEST_ASSERT_FALSE(faBytesToHex(nullptr, sizeof(bytes), hex, sizeof(hex)));
  TEST_ASSERT_FALSE(faBytesToHex(bytes, sizeof(bytes), nullptr, sizeof(hex)));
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

void test_fa_lcd_animating(void) {
  // Layar startup digambar cepat; READY juga agar jendela 600 ms terlihat.
  TEST_ASSERT_TRUE(faLcdAnimating(FA_LCD_SPLASH));
  TEST_ASSERT_TRUE(faLcdAnimating(FA_LCD_LOGO));
  TEST_ASSERT_TRUE(faLcdAnimating(FA_LCD_BOOT));
  TEST_ASSERT_TRUE(faLcdAnimating(FA_LCD_DIAGNOSTIC));
  TEST_ASSERT_TRUE(faLcdAnimating(FA_LCD_READY));
  // Keadaan tetap tidak perlu redraw 150 ms.
  TEST_ASSERT_FALSE(faLcdAnimating(FA_LCD_MONITOR));
  TEST_ASSERT_FALSE(faLcdAnimating(FA_LCD_ALARM));
  TEST_ASSERT_FALSE(faLcdAnimating(FA_LCD_SENSOR_FAULT));
  TEST_ASSERT_FALSE(faLcdAnimating(FA_LCD_SENSOR_INIT));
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
  // Varian seni tak dikenal juga tidak menghasilkan data (bukan varian lain).
  TEST_ASSERT_EQUAL_INT(0, strlen(faLcdArtRow((FaLcdArt)99, 0, 0)));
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

void test_fa_history_level(void) {
  // Mode 4-level: skala air elektroda diteruskan apa adanya.
  TEST_ASSERT_EQUAL_INT(0, faHistoryLevel(0, false));
  TEST_ASSERT_EQUAL_INT(3, faHistoryLevel(3, true));
  TEST_ASSERT_EQUAL_INT(4, faHistoryLevel(4, true));
  // Mode satu-level: hanya basah/kering, basah = batas bawah L1.
  TEST_ASSERT_EQUAL_INT(1, faHistoryLevel(0, true));
  // Nilai di luar rentang dijepit, bukan dibiarkan lolos ke JSON.
  TEST_ASSERT_EQUAL_INT(0, faHistoryLevel(-2, false));
  TEST_ASSERT_EQUAL_INT(4, faHistoryLevel(9, false));
  TEST_ASSERT_EQUAL_INT(4, faHistoryLevel(9, true));
}

void test_fa_history_level_edges(void) {
  // A positive explicit level wins even when the wet flag is stale/false.
  TEST_ASSERT_EQUAL_INT(1, faHistoryLevel(1, false));
  TEST_ASSERT_EQUAL_INT(2, faHistoryLevel(2, true));
  // Clamping happens first: -2 becomes 0, then wet lifts it to L1.
  TEST_ASSERT_EQUAL_INT(1, faHistoryLevel(-2, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_fa_clamp_adc);
  RUN_TEST(test_fa_median5);
  RUN_TEST(test_fa_adc_to_volts);
  RUN_TEST(test_fa_adc_to_volts_calibrated);
  RUN_TEST(test_fa_sensor_valid);
  RUN_TEST(test_fa_next_sensor_state);
  RUN_TEST(test_fa_next_alarm);
  RUN_TEST(test_fa_sensor_alarm_composite);
  RUN_TEST(test_fa_next_net_state);
  RUN_TEST(test_fa_next_persist);
  RUN_TEST(test_fa_next_auth_state);
  RUN_TEST(test_fa_next_ota_state);
  RUN_TEST(test_fa_next_mqtt_state);
  RUN_TEST(test_fa_state_keys_safe_defaults);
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
  RUN_TEST(test_fa_mode_cycle_wraps);
  RUN_TEST(test_fa_mqtt_pure_helpers);
  RUN_TEST(test_fa_authority_helpers);
  RUN_TEST(test_fa_mqtt_contract);
  RUN_TEST(test_fa_origin_allowed);
  RUN_TEST(test_fa_enroll_body_only);
  RUN_TEST(test_fa_port_security);
  RUN_TEST(test_fa_token_and_ap_policy);
  RUN_TEST(test_fa_appendf_sentinel);
  RUN_TEST(test_fa_pad_row);
  RUN_TEST(test_fa_lcd_spinner_frames);
  RUN_TEST(test_fa_lcd_state_priority);
  RUN_TEST(test_fa_lcd_animating);
  RUN_TEST(test_fa_lcd_state_keys);
  RUN_TEST(test_fa_lcd_ascii_art_geometry);
  RUN_TEST(test_fa_lcd_progress_uses_real_steps);
  RUN_TEST(test_fa_history_level);
  RUN_TEST(test_fa_history_level_edges);
  return UNITY_END();
}
