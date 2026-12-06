// mqtt.h - integrasi MQTT / Home Assistant, SEPENUHNYA opt-in.
//
// Tanpa FLOODALERT_ENABLE_MQTT file ini tidak menghasilkan kode atau simbol.
// Kata sandi dashboard (FLOODALERT_TOKEN) tidak pernah dipakai sebagai kredensial
// MQTT; broker dan kredensial harus dikonfigurasi terpisah lewat secrets.h.
#pragma once

#if defined(FLOODALERT_ENABLE_MQTT)

#include <Arduino.h>
#include <inttypes.h>
#include <WiFi.h>
#if defined(FLOODALERT_MQTT_TLS)
// TLS is opt-in and MUST verify the broker CA; verification is never bypassed.
#include <WiFiClientSecure.h>
#if !defined(FLOODALERT_MQTT_CA_CERT)
#error "FLOODALERT_MQTT_TLS wajib disertai FLOODALERT_MQTT_CA_CERT (CA PEM broker)"
#endif
static const char FA_MQTT_CA_CERT[] = FLOODALERT_MQTT_CA_CERT;
#endif
#include <PubSubClient.h>
#include "logic.h"

#if defined(FLOODALERT_BROKER)
static const char FA_MQTT_BROKER[] = FLOODALERT_BROKER;
#else
static const char FA_MQTT_BROKER[] = "";
#endif

// MQTT credentials are independent of the dashboard token; FLOODALERT_TOKEN is
// never reused here. Both must be defined together or neither is used.
#if defined(FLOODALERT_MQTT_USER) && defined(FLOODALERT_MQTT_PASS)
static const char FA_MQTT_USER[] = FLOODALERT_MQTT_USER;
static const char FA_MQTT_PASS[] = FLOODALERT_MQTT_PASS;
#else
static const char *const FA_MQTT_USER = nullptr;
static const char *const FA_MQTT_PASS = nullptr;
#endif

// Default port follows the transport; an explicit FLOODALERT_MQTT_PORT wins.
#if defined(FLOODALERT_MQTT_PORT)
static const uint16_t FA_MQTT_PORT = FLOODALERT_MQTT_PORT;
#elif defined(FLOODALERT_MQTT_TLS)
static const uint16_t FA_MQTT_PORT = 8883u;
#else
static const uint16_t FA_MQTT_PORT = 1883u;
#endif

static const unsigned long FA_MQTT_PUBLISH_MS = 2000UL;
static const uint16_t FA_MQTT_BUFFER_SIZE = 1536u;
// WiFiClient::setTimeout() memakai milidetik; nilai 2 di sini berarti 2 ms
// dan membuat handshake TCP nyaris selalu gagal.
static const uint16_t FA_MQTT_TCP_TIMEOUT_MS = 2000u;

#if defined(FLOODALERT_MQTT_TLS)
static WiFiClientSecure faMqttNet;
#else
static WiFiClient faMqttNet;
#endif
static PubSubClient faMqttClient(faMqttNet);
static char faMqttNode[7] = {0};
static char faMqttClientId[80] = {0};
static char faMqttTeleTopic[96] = {0};
static char faMqttWillTopic[96] = {0};
static uint32_t faMqttLastAttemptMs = 0;
static uint32_t faMqttLastPublishMs = 0;
static uint32_t faMqttBackoffMs = faMqttNextBackoffMs(0);
static unsigned int faMqttFailures = 0;
static FaMqttState faMqttState = FA_MQTT_OFF;

static void mqttInit(const char *node) {
  if (!node || !faMqttConfigured(FA_MQTT_BROKER)) {
    Serial.println("MQTT tidak dikonfigurasi (FLOODALERT_BROKER kosong/placeholder)");
    return;
  }
  snprintf(faMqttNode, sizeof(faMqttNode), "%s", node);
  // MQTT client id is random per boot, NEVER derived from the MAC (the MAC is
  // used only for the Home Assistant device id / topics, not for this id).
  const uint32_t r1 = esp_random(), r2 = esp_random();
  const uint32_t r3 = esp_random(), r4 = esp_random();
  snprintf(faMqttClientId, sizeof(faMqttClientId),
           "floodalert-%08" PRIx32 "%08" PRIx32 "%08" PRIx32 "%08" PRIx32,
           r1, r2, r3, r4);
  faMqttTopic(FA_MQTT_TELE, node, node, nullptr, faMqttTeleTopic,
              sizeof(faMqttTeleTopic));
  faMqttTopic(FA_MQTT_LWT, node, node, nullptr, faMqttWillTopic,
              sizeof(faMqttWillTopic));
  faMqttClient.setServer(FA_MQTT_BROKER, FA_MQTT_PORT);
  faMqttClient.setBufferSize(FA_MQTT_BUFFER_SIZE);
#if defined(FLOODALERT_MQTT_TLS)
  faMqttNet.setCACert(FA_MQTT_CA_CERT);  // verified TLS; no bypass of CA checks
#endif
  faMqttNet.setTimeout(FA_MQTT_TCP_TIMEOUT_MS);
}

// Konfigurasi discovery dikirim retained setelah CONNECT, sebelum telemetri.
// Mengembalikan true hanya bila semua konfigurasi berhasil dikirim.
static bool faMqttAnnounce() {
  size_t count = 0;
  const FaMqttEntity *entities = faMqttEntities(&count);
  char topic[128];
  char config[1024];
  int failures = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!faMqttTopic(FA_MQTT_DISCOVERY, faMqttNode, entities[i].id, entities[i].component, topic, sizeof(topic))) { ++failures; continue; }
    const size_t len = faBuildDiscoveryConfig(&entities[i], faMqttNode,
                                              config, sizeof(config));
    if (len == 0) { ++failures; continue; }
    if (!faMqttClient.publish(topic, config, true)) ++failures;
  }
  const size_t sent = (failures >= 0 && (size_t)failures <= count) ? count - (size_t)failures : 0;
  if (failures > 0) {
    Serial.print("MQTT: "); Serial.print(failures);
    Serial.println(" konfigurasi discovery gagal dikirim");
  }
  Serial.print("MQTT: "); Serial.print(sent);
  Serial.println(" konfigurasi discovery dikirim");
  return failures == 0;
}

// LWT dipasang di dalam connect(), sebelum paket CONNECT dikirim.
static bool faMqttConnect() {
  if (faMqttClient.connected()) return true;
  if (!faMqttClient.connect(faMqttClientId, FA_MQTT_USER, FA_MQTT_PASS,
                            faMqttWillTopic, 0, true, "offline")) return false;
  // Nilai balik publish() diperiksa (M-16): gagal kirim status online tidak senyap.
  // Topic, payload "online", retained, dan semantik LWT tidak berubah.
  int failures = 0;
  if (!faMqttClient.publish(faMqttWillTopic, "online", true)) ++failures;
  if (failures > 0) Serial.println("MQTT: gagal mengirim status online");
  if (!faMqttAnnounce()) ++failures;
  if (failures > 0) {
    faMqttClient.disconnect();
    return false;
  }
  return true;
}

static void faMqttLogState() {
  static FaMqttState prevFaMqttState = FA_MQTT_OFF;
  if (faMqttState != prevFaMqttState) {
    Serial.print("STATE mqtt=");
    Serial.println(faMqttStateKey(faMqttState));
    prevFaMqttState = faMqttState;
  }
}

// Dipanggil dari loop() setelah server.handleClient(), jadi HTTP tidak menunggu.
static void mqttLoop() {
  if (!faMqttConfigured(FA_MQTT_BROKER) || !faMqttNode[0] ||
      netState != NET_STA) return;
  const uint32_t now = millis();
  if (!faMqttClient.connected()) {
    // Gate above ensured configured+node+STA; enabled is compile-time here.
    faMqttState = faNextMqttState(
        faMqttState, true, true, false,
        faMqttShouldAttempt(now, faMqttLastAttemptMs, faMqttBackoffMs));
    faMqttLogState();
    if (faMqttState != FA_MQTT_CONNECT) return;
    faMqttLastAttemptMs = now;
    if (faMqttConnect()) {
      faMqttFailures = 0;
      faMqttBackoffMs = faMqttNextBackoffMs(0);
    } else {
      ++faMqttFailures;
      faMqttBackoffMs = faMqttNextBackoffMs(faMqttFailures);
    }
    faMqttState = faNextMqttState(faMqttState, true, true,
                                  faMqttClient.connected(), false);
    faMqttLogState();
    return;
  }
  faMqttState = faNextMqttState(faMqttState, true, true, true, false);
  faMqttLogState();
  if (now - faMqttLastPublishMs >= FA_MQTT_PUBLISH_MS) {
    faMqttLastPublishMs = now;
    static char payload[1400];
    int failures = 0;
    // Sukses telemetri hanya bila faStatusJsonRender(...) true DAN publish(...)
    // true; kegagalan publish dilaporkan, tidak senyap (M-16).
    FaStatusSnapshot snap = captureStatus();
    if (faStatusJsonRender(&snap, payload, sizeof(payload), true)) {
      if (!faMqttClient.publish(faMqttTeleTopic, payload)) ++failures;
    }
    if (failures > 0) Serial.println("MQTT: gagal mengirim telemetri");
  }
  faMqttClient.loop();
}

#endif  // FLOODALERT_ENABLE_MQTT
