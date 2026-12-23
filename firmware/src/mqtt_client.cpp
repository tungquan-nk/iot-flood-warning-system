#include "config.h"

#if defined(NODE_ROLE_GATEWAY)

#include "mqtt_client.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <MQTTClient.h>
#include <WiFi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr unsigned long WIFI_RETRY_MS = 10000UL;
constexpr unsigned long MQTT_RETRY_MS = 5000UL;
constexpr unsigned long STATUS_RETRY_MS = 1000UL;
constexpr size_t TOPIC_SIZE = 80;

WiFiClient g_wifiClient;
MQTTClient g_mqttClient(512);
MqttCommandCallback g_commandCallback = nullptr;
unsigned long g_lastWifiAttemptMs = 0;
unsigned long g_lastMqttAttemptMs = 0;
unsigned long g_lastStatusAttemptMs = 0;
bool g_wifiAttempted = false;
bool g_mqttAttempted = false;
bool g_sessionReady = false;
char g_willTopic[TOPIC_SIZE];

// Lưu trạng thái từng node kèm cờ dirty để gửi bù lại khi mạng WiFi/MQTT vừa khôi phục
struct NodeStatus {
  char nodeId[16];
  unsigned long lastTelemetryMs;
  bool used;
  bool online;
  bool dirty;
};
NodeStatus g_statuses[MAX_TRACKED_NODES] = {};

NodeStatus* getStatus(const char* nodeId) {
  if (nodeId == nullptr || nodeId[0] == '\0' || strlen(nodeId) >= sizeof(g_statuses[0].nodeId)) {
    return nullptr;
  }
  for (auto& status : g_statuses) {
    if (status.used && strcmp(status.nodeId, nodeId) == 0) return &status;
  }
  for (auto& status : g_statuses) {
    if (!status.used) {
      status.used = true;
      snprintf(status.nodeId, sizeof(status.nodeId), "%s", nodeId);
      return &status;
    }
  }
  Serial.println("[MQTT] Cannot track status: node table full");
  return nullptr;
}

bool publishStatus(NodeStatus& status) {
  char topic[TOPIC_SIZE];
  const int len = snprintf(topic, sizeof(topic), "%s/%s/status", MQTT_TOPIC_PREFIX, status.nodeId);
  if (len < 0 || static_cast<size_t>(len) >= sizeof(topic)) return false;
  const char* payload = status.online ? "{\"status\":\"online\"}" : "{\"status\":\"offline\"}";
  // Publish retained với QoS 1 để backend/app mới mở vẫn đọc được trạng thái cuối
  if (!g_sessionReady || !g_mqttClient.publish(topic, payload, true, 1)) return false;
  status.dirty = false;
  return true;
}

// Xử lý bản tin từ topic flood_system/nodes/<node_id>/command
void onMessage(MQTTClient*, char topic[], char payload[], int length) {
  const size_t prefixLen = strlen(MQTT_TOPIC_PREFIX);
  const size_t topicLen = strlen(topic);
  const char suffix[] = "/command";
  const size_t suffixLen = sizeof(suffix) - 1;
  if (topicLen <= prefixLen + 1 + suffixLen ||
      strncmp(topic, MQTT_TOPIC_PREFIX, prefixLen) != 0 || topic[prefixLen] != '/' ||
      strcmp(topic + topicLen - suffixLen, suffix) != 0 || length <= 0) {
    return;
  }

  const char* nodeStart = topic + prefixLen + 1;
  const size_t nodeLen = topicLen - prefixLen - 1 - suffixLen;
  PumpCommand cmd{};
  if (nodeLen == 0 || nodeLen >= sizeof(cmd.nodeId) || memchr(nodeStart, '/', nodeLen) != nullptr) return;
  memcpy(cmd.nodeId, nodeStart, nodeLen);
  cmd.nodeId[nodeLen] = '\0';
  // Chỉ node_01 có bơm & nhận lệnh qua LoRa; bỏ qua lệnh dành cho các node giả lập khác
  if (strcmp(cmd.nodeId, "node_01") != 0) return;

  JsonDocument doc;
  if (deserializeJson(doc, payload, static_cast<size_t>(length)) ||
      !doc["mode"].is<const char*>() || !doc["pump_command"].is<bool>()) {
    Serial.println("[MQTT] Invalid command JSON or field types");
    return;
  }
  const char* mode = doc["mode"];
  if (strcmp(mode, "AUTO") == 0) cmd.mode = ControlMode::AUTO;
  else if (strcmp(mode, "MANUAL") == 0) cmd.mode = ControlMode::MANUAL;
  else {
    Serial.println("[MQTT] Invalid command mode");
    return;
  }
  cmd.pumpCommand = doc["pump_command"].as<bool>();
  if (g_commandCallback != nullptr) g_commandCallback(cmd);
}
}  // namespace

void mqttInit(MqttCommandCallback onCommand) {
  g_commandCallback = onCommand;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  g_mqttClient.begin(MQTT_BROKER_HOST, MQTT_BROKER_PORT, g_wifiClient);
  g_mqttClient.onMessageAdvanced(onMessage);
  g_mqttClient.setTimeout(1000);

  snprintf(g_willTopic, sizeof(g_willTopic), "%s", MQTT_GATEWAY_STATUS_TOPIC);
  g_mqttClient.setWill(g_willTopic, "{\"status\":\"offline\"}", true, 1);
  Serial.printf("[MQTT] Gateway initialized (broker=%s:%u)\n", MQTT_BROKER_HOST, MQTT_BROKER_PORT);
}

void mqttLoop() {
  const unsigned long nowMs = millis();
  if (WiFi.status() != WL_CONNECTED) {
    g_sessionReady = false;
    if (!g_wifiAttempted || nowMs - g_lastWifiAttemptMs >= WIFI_RETRY_MS) {
      g_wifiAttempted = true;
      g_lastWifiAttemptMs = nowMs;
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      Serial.println("[WiFi] Connecting");
    }
    return;
  }

  if (!g_mqttClient.connected()) {
    g_sessionReady = false;
    if (g_mqttAttempted && nowMs - g_lastMqttAttemptMs < MQTT_RETRY_MS) return;
    g_mqttAttempted = true;
    g_lastMqttAttemptMs = nowMs;
    const bool connected = MQTT_USERNAME[0] != '\0'
        ? g_mqttClient.connect(GATEWAY_ID, MQTT_USERNAME, MQTT_PASSWORD)
        : g_mqttClient.connect(GATEWAY_ID);
    if (!connected) {
      Serial.printf("[MQTT] Connect failed: error=%d returnCode=%d localIP=%s gateway=%s broker=%s:%u; will retry\n",
                    static_cast<int>(g_mqttClient.lastError()),
                    static_cast<int>(g_mqttClient.returnCode()),
                    WiFi.localIP().toString().c_str(), WiFi.gatewayIP().toString().c_str(),
                    MQTT_BROKER_HOST, MQTT_BROKER_PORT);
      return;
    }
    char commandTopic[TOPIC_SIZE];
    snprintf(commandTopic, sizeof(commandTopic), "%s/+/command", MQTT_TOPIC_PREFIX);
    if (!g_mqttClient.subscribe(commandTopic, 1) ||
        !g_mqttClient.publish(g_willTopic, "{\"status\":\"online\"}", true, 1)) {
      Serial.println("[MQTT] Session setup failed; reconnecting");
      g_mqttClient.disconnect();
      return;
    }
    g_sessionReady = true;
    for (auto& status : g_statuses) {
      if (status.used) status.dirty = true;
    }
    Serial.println("[MQTT] Connected and subscribed");
  }

  if (!g_mqttClient.loop()) {
    g_sessionReady = false;
    return;
  }
  if (nowMs - g_lastStatusAttemptMs >= STATUS_RETRY_MS) {
    g_lastStatusAttemptMs = nowMs;
    for (auto& status : g_statuses) {
      if (!status.used) continue;
      // Tránh đẩy nhầm trạng thái online cũ nếu gateway mất mạng lâu hơn thời gian timeout
      if (status.online && nowMs - status.lastTelemetryMs > NODE_OFFLINE_TIMEOUT_MS) {
        status.online = false;
        status.dirty = true;
      }
      if (status.dirty && !publishStatus(status)) break;
    }
  }
}

bool mqttIsConnected() {
  return g_sessionReady && WiFi.status() == WL_CONNECTED && g_mqttClient.connected();
}

bool mqttPublishTelemetry(const NodeTelemetry& data) {
  NodeStatus* status = getStatus(data.nodeId);
  if (status != nullptr) {
    status->lastTelemetryMs = millis();
    if (!status->online) {
      status->online = true;
      status->dirty = true;
    }
  }
  if (!mqttIsConnected() || !isfinite(data.waterLevelCm) || !isfinite(data.levelRateCmPerSec)) return false;
  char topic[TOPIC_SIZE];
  const int len = snprintf(topic, sizeof(topic), "%s/%s/telemetry", MQTT_TOPIC_PREFIX, data.nodeId);
  if (len < 0 || static_cast<size_t>(len) >= sizeof(topic)) return false;
  JsonDocument doc;
  doc["node_id"] = data.nodeId;
  doc["water_level_cm"] = roundf(data.waterLevelCm * 10.0f) / 10.0f;
  doc["level_rate_cm_s"] = roundf(data.levelRateCmPerSec * 100.0f) / 100.0f;
  doc["pump_active"] = data.pumpActive;
  doc["alert_level"] = alertLevelToStr(data.alertLevel);
  char payload[192];
  if (serializeJson(doc, payload, sizeof(payload)) >= sizeof(payload) - 1) return false;
  return g_mqttClient.publish(topic, payload, false, 0);
}

bool mqttPublishNodeStatus(const char* nodeId, bool online) {
  NodeStatus* status = getStatus(nodeId);
  if (status == nullptr) return false;
  status->online = online;
  if (online) status->lastTelemetryMs = millis();
  status->dirty = true;
  return publishStatus(*status);
}

#endif  // NODE_ROLE_GATEWAY
