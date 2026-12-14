#include "config.h"

#if defined(NODE_ROLE_GATEWAY)

#include "mqtt_client.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <math.h>
#include <stdio.h>

namespace {

WiFiClient g_wifiClient;
PubSubClient g_mqttClient(g_wifiClient);
MqttCommandCallback g_commandCallback = nullptr;

}  // namespace

void mqttInit(MqttCommandCallback onCommand) {
  g_commandCallback = onCommand;

  // TODO [TV2]:
  // 1. Configure WiFi.mode(WIFI_STA) and start WiFi.begin(WIFI_SSID, WIFI_PASSWORD)
  // 2. Configure g_mqttClient.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT)
  // 3. Configure g_mqttClient.setCallback(...) to parse topic:
  //      "<MQTT_TOPIC_PREFIX>/<node_id>/command"
  //    and payload JSON:
  //      {"mode": "AUTO" | "MANUAL", "pump_command": true | false}
  //    then invoke g_commandCallback(cmd) so Gateway forwards to LoRa.
  Serial.printf("[MQTT-STUB] Initialized for %s (broker=%s:%u) — waiting for TV2 WiFi/MQTT implementation\n",
                GATEWAY_ID, MQTT_BROKER_HOST, MQTT_BROKER_PORT);
}

void mqttLoop() {
  // TODO [TV2]:
  // Implement non-blocking WiFi & MQTT auto-reconnect here:
  // - If WiFi.status() != WL_CONNECTED: retry periodically without blocking delay()
  // - If !g_mqttClient.connected(): connect with LWT on
  //     "<MQTT_TOPIC_PREFIX>/gateway_01/status" (or per-node status),
  //     subscribe "<MQTT_TOPIC_PREFIX>/+/command" (QoS 1)
  // - Call g_mqttClient.loop()
}

bool mqttIsConnected() {
  // TODO [TV2]: return g_mqttClient.connected();
  return false;
}

bool mqttPublishTelemetry(const NodeTelemetry& data) {
  char topic[64];
  snprintf(topic, sizeof(topic), "%s/%s/telemetry", MQTT_TOPIC_PREFIX, data.nodeId);

  JsonDocument doc;
  doc["node_id"] = data.nodeId;
  doc["water_level_cm"] = roundf(data.waterLevelCm * 100.0f) / 100.0f;
  doc["flow_rate_lpm"] = roundf(data.flowRateLpm * 100.0f) / 100.0f;
  doc["pump_active"] = data.pumpActive;
  doc["alert_level"] = alertLevelToStr(data.alertLevel);

  char payload[192];
  serializeJson(doc, payload, sizeof(payload));

  // TODO [TV2]: Replace Serial stub with:
  //   if (!g_mqttClient.connected()) return false;
  //   return g_mqttClient.publish(topic, payload);  // QoS 0
  Serial.printf("[MQTT-STUB] PUB %s -> %s\n", topic, payload);
  return true;
}

bool mqttPublishNodeStatus(const char* nodeId, bool online) {
  char topic[64];
  snprintf(topic, sizeof(topic), "%s/%s/status", MQTT_TOPIC_PREFIX, nodeId);

  JsonDocument doc;
  doc["status"] = online ? "online" : "offline";

  char payload[64];
  serializeJson(doc, payload, sizeof(payload));

  // TODO [TV2]: Replace Serial stub with:
  //   if (!g_mqttClient.connected()) return false;
  //   return g_mqttClient.publish(topic, payload, true);  // retained=true
  Serial.printf("[MQTT-STUB] PUB (retain) %s -> %s\n", topic, payload);
  return true;
}

#endif  // NODE_ROLE_GATEWAY
