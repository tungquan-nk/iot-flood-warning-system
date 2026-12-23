#include "lora_comm.h"
#include "config.h"

#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

constexpr size_t LORA_LINE_BUF_SIZE = 96;
char g_rxBuf[LORA_LINE_BUF_SIZE] = {0};
size_t g_rxLen = 0;

// Tính checksum XOR cho phần nội dung nằm giữa '$' và '*'
uint8_t computeXorChecksum(const char* payload, size_t len) {
  uint8_t cs = 0;
  for (size_t i = 0; i < len; ++i) {
    cs ^= static_cast<uint8_t>(payload[i]);
  }
  return cs;
}

bool parseHexByte(const char* hex, uint8_t& out) {
  if (!isxdigit(static_cast<unsigned char>(hex[0])) ||
      !isxdigit(static_cast<unsigned char>(hex[1]))) {
    return false;
  }
  char tmp[3] = {hex[0], hex[1], '\0'};
  out = static_cast<uint8_t>(strtoul(tmp, nullptr, 16));
  return true;
}

bool sendFramedPacket(const char* body) {
  const size_t bodyLen = strlen(body);
  const uint8_t cs = computeXorChecksum(body, bodyLen);

  char frame[LORA_LINE_BUF_SIZE];
  const int written = snprintf(frame, sizeof(frame), "$%s*%02X\n", body, cs);
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(frame)) {
    Serial.println("[LORA] TX (FAIL): frame buffer overflow");
    return false;
  }

  const size_t bytesSent =
      Serial2.write(reinterpret_cast<const uint8_t*>(frame), static_cast<size_t>(written));
  const bool ok = (bytesSent == static_cast<size_t>(written));
  Serial.printf("[LORA] TX (%s, %u/%dB): %.*s\n",
                ok ? "OK" : "FAIL",
                static_cast<unsigned>(bytesSent),
                written,
                written - 1,
                frame);
  return ok;
}

// Đọc từng byte UART2 không chặn, trả true khi gom đủ 1 khung đúng checksum XOR
bool pollVerifiedFrameBody(char* outBody, size_t outCap) {
  while (Serial2.available() > 0) {
    const char ch = static_cast<char>(Serial2.read());
    if (ch == '\r') {
      continue;
    }
    if (ch == '\n') {
      g_rxBuf[g_rxLen] = '\0';
      const size_t lineLen = g_rxLen;
      g_rxLen = 0;

      if (lineLen < 5 || g_rxBuf[0] != '$') {
        continue;
      }

      const char* star = strchr(g_rxBuf + 1, '*');
      if (star == nullptr || strlen(star + 1) < 2) {
        continue;
      }

      uint8_t expectedCs = 0;
      if (!parseHexByte(star + 1, expectedCs)) {
        continue;
      }

      const size_t bodyLen = static_cast<size_t>(star - (g_rxBuf + 1));
      if (bodyLen == 0 || bodyLen >= outCap) {
        continue;
      }

      const uint8_t actualCs = computeXorChecksum(g_rxBuf + 1, bodyLen);
      if (actualCs != expectedCs) {
        Serial.println("[LORA] Checksum mismatch, frame dropped");
        continue;
      }

      memcpy(outBody, g_rxBuf + 1, bodyLen);
      outBody[bodyLen] = '\0';
      return true;
    }

    if (ch == '$' && g_rxLen > 0) {
      // Gặp '$' giữa chừng nghĩa là khung trước bị đứt -> đồng bộ lại từ đầu
      g_rxLen = 0;
    }

    if (g_rxLen < LORA_LINE_BUF_SIZE - 1) {
      g_rxBuf[g_rxLen++] = ch;
    } else {
      // Tràn buffer thì bỏ khung hiện tại để tránh ghi đè bộ nhớ
      g_rxLen = 0;
    }
  }
  return false;
}

#if USE_MOCK_LORA && defined(NODE_ROLE_GATEWAY)
struct MockNodeState {
  ControlMode mode;
  bool pumpActive;
  uint32_t step;
};

MockNodeState g_mockNode1 = {ControlMode::AUTO, false, 0};
uint32_t g_mockNode2Step = 0;
unsigned long g_lastMockEmitMs = 0;
bool g_emitNode1Turn = true;
#endif

}  // namespace

void loraInit() {
#if USE_MOCK_LORA && defined(NODE_ROLE_GATEWAY)
  Serial.println("[LORA-MOCK] Enabled: generating synthetic telemetry for node_01 & node_02");
  g_lastMockEmitMs = millis();
#else
  // Đặt M0=LOW, M1=LOW để E32 chạy Transparent Mode (9600-8N1, không dùng AUX)
  pinMode(PIN_LORA_M0, OUTPUT);
  pinMode(PIN_LORA_M1, OUTPUT);
  digitalWrite(PIN_LORA_M0, LOW);
  digitalWrite(PIN_LORA_M1, LOW);

  Serial2.begin(LORA_BAUD_RATE, SERIAL_8N1, PIN_LORA_RX, PIN_LORA_TX);
  delay(50);
  Serial.printf("[LORA] UART2 Transparent Mode ready (RX=%u, TX=%u, %lu bps)\n",
                PIN_LORA_RX, PIN_LORA_TX, LORA_BAUD_RATE);
#endif
}

bool loraSendTelemetry(const NodeTelemetry& data) {
  char body[LORA_LINE_BUF_SIZE];
  const int len = snprintf(
      body, sizeof(body), "T,%s,%.1f,%.2f,%d,%d",
      data.nodeId,
      static_cast<double>(data.waterLevelCm),
      static_cast<double>(data.levelRateCmPerSec),
      data.pumpActive ? 1 : 0,
      static_cast<int>(data.alertLevel));
  if (len <= 0 || static_cast<size_t>(len) >= sizeof(body)) {
    Serial.println("[LORA] TX telemetry (FAIL): payload truncated");
    return false;
  }
  return sendFramedPacket(body);
}

bool loraSendCommand(const PumpCommand& cmd) {
#if USE_MOCK_LORA && defined(NODE_ROLE_GATEWAY)
  if (strcmp(cmd.nodeId, "node_01") == 0) {
    g_mockNode1.mode = cmd.mode;
    if (cmd.mode == ControlMode::MANUAL) {
      g_mockNode1.pumpActive = cmd.pumpCommand;
    }
  }
  Serial.printf("[LORA-MOCK] Applied command -> %s: mode=%s, pump=%s\n",
                cmd.nodeId, controlModeToStr(cmd.mode), cmd.pumpCommand ? "true" : "false");
  return true;
#else
  char body[LORA_LINE_BUF_SIZE];
  const char modeChar = (cmd.mode == ControlMode::MANUAL) ? 'M' : 'A';
  const int len = snprintf(
      body, sizeof(body), "C,%s,%c,%d",
      cmd.nodeId,
      modeChar,
      cmd.pumpCommand ? 1 : 0);
  if (len <= 0 || static_cast<size_t>(len) >= sizeof(body)) {
    Serial.println("[LORA] TX command (FAIL): payload truncated");
    return false;
  }
  return sendFramedPacket(body);
#endif
}

// Nhận telemetry từ node_01/node_02 (khi USE_MOCK_LORA=1 sẽ tự sinh sóng sin giả lập)
bool loraReceiveTelemetry(NodeTelemetry& out) {
#if USE_MOCK_LORA && defined(NODE_ROLE_GATEWAY)
  const unsigned long nowMs = millis();
  if (nowMs - g_lastMockEmitMs < MOCK_LORA_INTERVAL_MS) {
    return false;
  }
  g_lastMockEmitMs = nowMs;

  const float emitCycleSec = static_cast<float>(MOCK_LORA_INTERVAL_MS * 2UL) / 1000.0f;

  if (g_emitNode1Turn) {
    g_emitNode1Turn = false;
    const float phase = static_cast<float>(g_mockNode1.step) * 0.15f;
    const float water = 10.5f + 7.5f * sinf(phase);
    float rateCmPerSec = (7.5f * 0.15f * cosf(phase)) / emitCycleSec;
    if (fabsf(rateCmPerSec) < LEVEL_RATE_DEADBAND_CM_S) {
      rateCmPerSec = 0.0f;
    }
    g_mockNode1.step++;

    AlertLevel alert = AlertLevel::NORMAL;
    if (water >= LEVEL_DANGER_CM) {
      alert = AlertLevel::DANGER;
    } else if (water >= LEVEL_WARNING_CM) {
      alert = AlertLevel::WARNING;
    }

    if (g_mockNode1.mode == ControlMode::AUTO) {
      if (!g_mockNode1.pumpActive &&
          ((water >= PUMP_START_LEVEL_CM && rateCmPerSec > -MIN_DRAIN_RATE_CM_S) || alert == AlertLevel::DANGER)) {
        g_mockNode1.pumpActive = true;
      } else if (g_mockNode1.pumpActive && water <= PUMP_STOP_LEVEL_CM) {
        g_mockNode1.pumpActive = false;
      }
    }

    snprintf(out.nodeId, sizeof(out.nodeId), "%s", "node_01");
    out.waterLevelCm = roundf(water * 10.0f) / 10.0f;
    out.levelRateCmPerSec = roundf(rateCmPerSec * 100.0f) / 100.0f;
    out.pumpActive = g_mockNode1.pumpActive;
    out.alertLevel = alert;
    return true;
  }

  g_emitNode1Turn = true;
  const float phase2 = static_cast<float>(g_mockNode2Step) * 0.12f + 1.4f;
  const float water = 9.0f + 8.0f * sinf(phase2);
  float rateCmPerSec2 = (8.0f * 0.12f * cosf(phase2)) / emitCycleSec;
  if (fabsf(rateCmPerSec2) < LEVEL_RATE_DEADBAND_CM_S) {
    rateCmPerSec2 = 0.0f;
  }
  g_mockNode2Step++;

  AlertLevel alert = AlertLevel::NORMAL;
  if (water >= LEVEL_DANGER_CM) {
    alert = AlertLevel::DANGER;
  } else if (water >= LEVEL_WARNING_CM) {
    alert = AlertLevel::WARNING;
  }

  snprintf(out.nodeId, sizeof(out.nodeId), "%s", "node_02");
  out.waterLevelCm = roundf(water * 10.0f) / 10.0f;
  out.levelRateCmPerSec = roundf(rateCmPerSec2 * 100.0f) / 100.0f;
  out.pumpActive = false;
  out.alertLevel = alert;
  return true;
#else
  char body[LORA_LINE_BUF_SIZE];
  while (pollVerifiedFrameBody(body, sizeof(body))) {
    if (body[0] != 'T' || body[1] != ',') {
      continue;
    }

    char* savePtr = nullptr;
    char* tokType = strtok_r(body, ",", &savePtr);
    char* tokNode = strtok_r(nullptr, ",", &savePtr);
    char* tokWater = strtok_r(nullptr, ",", &savePtr);
    char* tokFlow = strtok_r(nullptr, ",", &savePtr);
    char* tokPump = strtok_r(nullptr, ",", &savePtr);
    char* tokAlert = strtok_r(nullptr, ",", &savePtr);

    if (!tokType || !tokNode || !tokWater || !tokFlow || !tokPump || !tokAlert) {
      continue;
    }

    snprintf(out.nodeId, sizeof(out.nodeId), "%s", tokNode);
    out.waterLevelCm = strtof(tokWater, nullptr);
    out.levelRateCmPerSec = strtof(tokFlow, nullptr);
    out.pumpActive = (atoi(tokPump) != 0);
    out.alertLevel = alertLevelFromInt(atoi(tokAlert));
    return true;
  }
  return false;
#endif
}

// Nhận lệnh điều khiển bơm từ gateway; node cảm biến chỉ giữ lại gói có đúng NODE_ID của mình
bool loraReceiveCommand(PumpCommand& out) {
#if USE_MOCK_LORA && defined(NODE_ROLE_GATEWAY)
  (void)out;
  return false;
#else
  char body[LORA_LINE_BUF_SIZE];
  while (pollVerifiedFrameBody(body, sizeof(body))) {
    if (body[0] != 'C' || body[1] != ',') {
      continue;
    }

    char* savePtr = nullptr;
    char* tokType = strtok_r(body, ",", &savePtr);
    char* tokNode = strtok_r(nullptr, ",", &savePtr);
    char* tokMode = strtok_r(nullptr, ",", &savePtr);
    char* tokPump = strtok_r(nullptr, ",", &savePtr);

    if (!tokType || !tokNode || !tokMode || !tokPump) {
      continue;
    }

#if defined(NODE_ROLE_FULL) || defined(NODE_ROLE_SENSOR_ONLY)
    if (strcmp(tokNode, NODE_ID) != 0) {
      continue;
    }
#endif

    snprintf(out.nodeId, sizeof(out.nodeId), "%s", tokNode);
    out.mode = controlModeFromStr(tokMode);
    out.pumpCommand = (atoi(tokPump) != 0);
    return true;
  }
  return false;
#endif
}
