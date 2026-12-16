#include <Arduino.h>
#include "config.h"
#include "lora_comm.h"
#include "types.h"

#if defined(NODE_ROLE_FULL) || defined(NODE_ROLE_SENSOR_ONLY)
#include "sensors.h"
#include "pump_led.h"
#endif

#if defined(NODE_ROLE_GATEWAY)
#include "mqtt_client.h"
#endif

// ============================================================================
// Role 1: NODE 1 (node_01) - Ultrasonic + Flow + Pump + 3 LEDs + LoRa
// ============================================================================
#if defined(NODE_ROLE_FULL)

namespace {
unsigned long g_lastTxMs = 0;
unsigned long g_nextTxIntervalMs = LORA_TX_INTERVAL_MS;
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Booting %s (NODE_ROLE_FULL) ===\n", NODE_ID);

  randomSeed(static_cast<uint32_t>(esp_random()));
  sensorsInit();
  pumpInit();
  ledInit();
  loraInit();

  g_lastTxMs = millis();
  g_nextTxIntervalMs = LORA_TX_INTERVAL_MS + static_cast<unsigned long>(random(0, LORA_TX_JITTER_MS + 1));
}

void loop() {
  const unsigned long nowMs = millis();

  sensorsUpdate(nowMs);

  PumpCommand cmd{};
  if (loraReceiveCommand(cmd)) {
    Serial.printf("[NODE1] LoRa cmd: mode=%s pump=%s\n",
                  controlModeToStr(cmd.mode), cmd.pumpCommand ? "ON" : "OFF");
    pumpApplyCommand(cmd);
  }

  const float waterLevelCm = sensorsGetWaterLevelCm();
  const float drainRateLpm = sensorsGetDrainRateLpm();
  const float pumpFlowLpm = sensorsGetPumpFlowLpm();
  const AlertLevel alertLevel = sensorsGetAlertLevel();

  pumpUpdate(waterLevelCm, drainRateLpm, pumpFlowLpm, alertLevel, nowMs);
  ledUpdate(alertLevel, pumpIsFaultLocked(), nowMs);

  if (nowMs - g_lastTxMs >= g_nextTxIntervalMs) {
    g_lastTxMs = nowMs;
    g_nextTxIntervalMs = LORA_TX_INTERVAL_MS + static_cast<unsigned long>(random(0, LORA_TX_JITTER_MS + 1));

    NodeTelemetry telemetry{};
    snprintf(telemetry.nodeId, sizeof(telemetry.nodeId), "%s", NODE_ID);
    telemetry.waterLevelCm = waterLevelCm;
    telemetry.flowRateLpm = drainRateLpm;
    telemetry.pumpActive = pumpIsActive();
    telemetry.alertLevel = alertLevel;

    loraSendTelemetry(telemetry);
    Serial.printf("[NODE1] TX water=%.2fcm (rawDist=%.2fcm) drain=%.2fL/m pumpFlow=%.2fL/m pump=%d health=%s mode=%s alert=%s\n",
                  telemetry.waterLevelCm,
                  sensorsGetRawDistanceCm(),
                  telemetry.flowRateLpm,
                  pumpFlowLpm,
                  telemetry.pumpActive ? 1 : 0,
                  pumpHealthToStr(pumpGetHealthState()),
                  controlModeToStr(pumpGetMode()),
                  alertLevelToStr(telemetry.alertLevel));
  }
}

// ============================================================================
// Role 2: NODE 2 (node_02) - Ultrasonic + 3 LEDs + LoRa
// ============================================================================
#elif defined(NODE_ROLE_SENSOR_ONLY)

namespace {
unsigned long g_lastTxMs = 0;
unsigned long g_nextTxIntervalMs = LORA_TX_INTERVAL_MS;
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Booting %s (NODE_ROLE_SENSOR_ONLY) ===\n", NODE_ID);

  randomSeed(static_cast<uint32_t>(esp_random()));
  sensorsInit();
  ledInit();
  loraInit();

  g_lastTxMs = millis();
  g_nextTxIntervalMs = LORA_TX_INTERVAL_MS + static_cast<unsigned long>(random(0, LORA_TX_JITTER_MS + 1));
}

void loop() {
  const unsigned long nowMs = millis();

  sensorsUpdate(nowMs);

  const AlertLevel alertLevel = sensorsGetAlertLevel();
  ledUpdate(alertLevel, false, nowMs);

  if (nowMs - g_lastTxMs >= g_nextTxIntervalMs) {
    g_lastTxMs = nowMs;
    g_nextTxIntervalMs = LORA_TX_INTERVAL_MS + static_cast<unsigned long>(random(0, LORA_TX_JITTER_MS + 1));

    NodeTelemetry telemetry{};
    snprintf(telemetry.nodeId, sizeof(telemetry.nodeId), "%s", NODE_ID);
    telemetry.waterLevelCm = sensorsGetWaterLevelCm();
    telemetry.flowRateLpm = sensorsGetDrainRateLpm();
    telemetry.pumpActive = false;
    telemetry.alertLevel = alertLevel;

    loraSendTelemetry(telemetry);
    Serial.printf("[NODE2] TX water=%.2fcm (rawDist=%.2fcm) drain=%.2fL/m alert=%s\n",
                  telemetry.waterLevelCm,
                  sensorsGetRawDistanceCm(),
                  telemetry.flowRateLpm,
                  alertLevelToStr(telemetry.alertLevel));
  }
}

// ============================================================================
// Role 3: NODE 3 (gateway_01) - LoRa <-> WiFi/MQTT Gateway
// ============================================================================
#elif defined(NODE_ROLE_GATEWAY)

namespace {

struct TrackedNode {
  char nodeId[16];
  unsigned long lastSeenMs;
  bool online;
  bool used;
};

TrackedNode g_trackedNodes[MAX_TRACKED_NODES] = {};
unsigned long g_lastTimeoutCheckMs = 0;

TrackedNode* findOrCreateTrackedNode(const char* nodeId) {
  for (uint8_t i = 0; i < MAX_TRACKED_NODES; ++i) {
    if (g_trackedNodes[i].used && strcmp(g_trackedNodes[i].nodeId, nodeId) == 0) {
      return &g_trackedNodes[i];
    }
  }
  for (uint8_t i = 0; i < MAX_TRACKED_NODES; ++i) {
    if (!g_trackedNodes[i].used) {
      g_trackedNodes[i].used = true;
      snprintf(g_trackedNodes[i].nodeId, sizeof(g_trackedNodes[i].nodeId), "%s", nodeId);
      g_trackedNodes[i].lastSeenMs = 0;
      g_trackedNodes[i].online = false;
      return &g_trackedNodes[i];
    }
  }
  return nullptr;
}

void onMqttCommand(const PumpCommand& cmd) {
  Serial.printf("[GATEWAY] Forward MQTT command -> LoRa: %s mode=%s pump=%s\n",
                cmd.nodeId, controlModeToStr(cmd.mode), cmd.pumpCommand ? "true" : "false");
  loraSendCommand(cmd);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\n=== Booting %s (NODE_ROLE_GATEWAY, mock_lora=%d) ===\n",
                GATEWAY_ID, USE_MOCK_LORA);

  loraInit();
  mqttInit(onMqttCommand);
}

void loop() {
  const unsigned long nowMs = millis();

  mqttLoop();

  NodeTelemetry telemetry{};
  if (loraReceiveTelemetry(telemetry)) {
    TrackedNode* tracked = findOrCreateTrackedNode(telemetry.nodeId);
    if (tracked != nullptr) {
      if (!tracked->online) {
        tracked->online = true;
        mqttPublishNodeStatus(tracked->nodeId, true);
      }
      tracked->lastSeenMs = nowMs;
    }
    mqttPublishTelemetry(telemetry);
  }

  if (nowMs - g_lastTimeoutCheckMs >= 1000UL) {
    g_lastTimeoutCheckMs = nowMs;
    for (uint8_t i = 0; i < MAX_TRACKED_NODES; ++i) {
      if (g_trackedNodes[i].used && g_trackedNodes[i].online) {
        if (nowMs - g_trackedNodes[i].lastSeenMs > NODE_OFFLINE_TIMEOUT_MS) {
          g_trackedNodes[i].online = false;
          mqttPublishNodeStatus(g_trackedNodes[i].nodeId, false);
        }
      }
    }
  }
}

#endif
