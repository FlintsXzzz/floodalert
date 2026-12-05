// mqtt.h - integrasi MQTT / Home Assistant, SEPENUHNYA opt-in.
//
// Tanpa FLOODALERT_ENABLE_MQTT file ini tidak menghasilkan kode atau simbol.
// Kata sandi dashboard (FLOODALERT_TOKEN) tidak pernah dipakai sebagai kredensial
// MQTT; broker dan kredensial harus dikonfigurasi terpisah lewat secrets.h.
#pragma once

#if defined(FLOODALERT_ENABLE_MQTT)

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "logic.h"

#if defined(FLOODALERT_BROKER)
static const char FA_MQTT_BROKER[] = FLOODALERT_BROKER;
#else
static const char FA_MQTT_BROKER[] = "";
#endif

static const unsigned long FA_MQTT_PUBLISH_MS = 2000UL;
static const uint16_t FA_MQTT_BUFFER_SIZE = 1536u;
// WiFiClient::setTimeout() memakai milidetik; nilai 2 di sini berarti 2 ms
// dan membuat handshake TCP nyaris selalu gagal.
static const uint16_t FA_MQTT_TCP_TIMEOUT_MS = 2000u;

static WiFiClient faMqttTcp;
static PubSubClient faMqttClient(faMqttTcp);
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
  snprintf(faMqttClientId, sizeof(faMqttClientId), "floodalert-%s", node);
  faMqttTopic(FA_MQTT_TELE, node, node, nullptr, faMqttTeleTopic,
              sizeof(faMqttTeleTopic));
  faMqttTopic(FA_MQTT_LWT, node, node, nullptr, faMqttWillTopic,
              sizeof(faMqttWillTopic));
  faMqttClient.setServer(FA_MQTT_BROKER, 1883);
  faMqttClient.setBufferSize(FA_MQTT_BUFFER_SIZE);
  faMqttTcp.setTimeout(FA_MQTT_TCP_TIMEOUT_MS);
}

// Konfigurasi discovery dikirim retained setelah CONNECT, sebelum telemetri.
static void faMqttAnnounce() {
  size_t count = 0;
  const FaMqttEntity *entities = faMqttEntities(&count);
  char topic[128];
  char config[1024];
  int failures = 0;
  for (size_t i = 0; i < count; ++i) {
    if (!faMqttTopic(FA_MQTT_DISCOVERY, faMqttNode, entities[i].id, entities[i].component, topic, sizeof(topic))) continue;
    const size_t len = faBuildDiscoveryConfig(&entities[i], faMqttNode,
                                              config, sizeof(config));
    if (len == 0) { ++failures; continue; }
    if (!faMqttClient.publish(topic, config, true)) ++failures;
  }
  if (failures > 0) {
    Serial.print("MQTT: "); Serial.print(failures);
    Serial.println(" konfigurasi discovery gagal dikirim");
  }
  Serial.print("MQTT: "); Serial.print(count);
  Serial.println(" konfigurasi discovery dikirim");
}

// LWT dipasang di dalam connect(), sebelum paket CONNECT dikirim.
static bool faMqttConnect() {
  if (faMqttClient.connected()) return true;
  if (!faMqttClient.connect(faMqttClientId, nullptr, nullptr,
                            faMqttWillTopic, 0, true, "offline")) return false;
  faMqttClient.publish(faMqttWillTopic, "online", true);
  faMqttAnnounce();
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
    if (buildStatusJson(payload, sizeof(payload), true)) {
      faMqttClient.publish(faMqttTeleTopic, payload);
    }
  }
  faMqttClient.loop();
}

#endif  // FLOODALERT_ENABLE_MQTT
