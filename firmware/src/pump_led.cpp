#include "config.h"

#if defined(NODE_ROLE_FULL) || defined(NODE_ROLE_SENSOR_ONLY)

#include "pump_led.h"
#include <Arduino.h>

namespace {

unsigned long g_lastBlinkMs = 0;
bool g_dangerLedState = false;
unsigned long g_lastFaultBlinkMs = 0;
bool g_faultLedPhase = false;

#if defined(NODE_ROLE_FULL)
ControlMode g_mode = ControlMode::AUTO;
bool g_pumpActive = false;
PumpHealthState g_health = PumpHealthState::OK;
uint8_t g_retryCount = 0;

unsigned long g_pumpOnSinceMs = 0;
unsigned long g_lowFlowSinceMs = 0;
unsigned long g_faultTriggeredMs = 0;

void writeRelayOutput(bool active) {
#if RELAY_ACTIVE_LOW
  digitalWrite(PIN_PUMP_RELAY, active ? LOW : HIGH);
#else
  digitalWrite(PIN_PUMP_RELAY, active ? HIGH : LOW);
#endif
}
#endif

}  // namespace

void ledInit() {
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);

  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_YELLOW, LOW);
  digitalWrite(PIN_LED_GREEN, HIGH);
}

// Nháy Đỏ-Vàng luân phiên khi bơm bị khóa lỗi; còn lại hiển thị theo mức ngập
void ledUpdate(AlertLevel alert, bool pumpFaultLocked, unsigned long nowMs) {
  if (pumpFaultLocked) {
    digitalWrite(PIN_LED_GREEN, LOW);
    if (nowMs - g_lastFaultBlinkMs >= LED_FAULT_BLINK_MS) {
      g_lastFaultBlinkMs = nowMs;
      g_faultLedPhase = !g_faultLedPhase;
    }
    digitalWrite(PIN_LED_RED, g_faultLedPhase ? HIGH : LOW);
    digitalWrite(PIN_LED_YELLOW, g_faultLedPhase ? LOW : HIGH);
    return;
  }

  switch (alert) {
    case AlertLevel::NORMAL:
      digitalWrite(PIN_LED_GREEN, HIGH);
      digitalWrite(PIN_LED_YELLOW, LOW);
      digitalWrite(PIN_LED_RED, LOW);
      g_dangerLedState = false;
      break;

    case AlertLevel::WARNING:
      digitalWrite(PIN_LED_GREEN, LOW);
      digitalWrite(PIN_LED_YELLOW, HIGH);
      digitalWrite(PIN_LED_RED, LOW);
      g_dangerLedState = false;
      break;

    case AlertLevel::DANGER:
      digitalWrite(PIN_LED_GREEN, LOW);
      digitalWrite(PIN_LED_YELLOW, LOW);
      if (nowMs - g_lastBlinkMs >= LED_DANGER_BLINK_MS) {
        g_lastBlinkMs = nowMs;
        g_dangerLedState = !g_dangerLedState;
      }
      digitalWrite(PIN_LED_RED, g_dangerLedState ? HIGH : LOW);
      break;
  }
}

#if defined(NODE_ROLE_FULL)

void pumpInit() {
  // Đưa chân relay về trạng thái tắt trước khi đặt OUTPUT để tránh bơm giật lúc boot
  writeRelayOutput(false);
  pinMode(PIN_PUMP_RELAY, OUTPUT);
  writeRelayOutput(false);
}

void pumpApplyCommand(const PumpCommand& cmd) {
  // Cứ có lệnh mới từ MQTT là xóa khóa lỗi và bộ đếm thử lại
  g_health = PumpHealthState::OK;
  g_retryCount = 0;
  g_lowFlowSinceMs = 0;
  g_mode = cmd.mode;

  if (g_mode == ControlMode::MANUAL) {
    g_pumpActive = cmd.pumpCommand;
    writeRelayOutput(g_pumpActive);
    if (g_pumpActive) {
      g_pumpOnSinceMs = millis();
    }
  } else if (g_pumpActive) {
    // Đang chạy MANUAL rồi chuyển về AUTO thì tính lại thời gian chờ nước mồi
    g_pumpOnSinceMs = millis();
  }
}

void pumpUpdate(float waterLevelCm,
                float levelRateCmPerSec,
                float pumpOutletFlowLpm,
                AlertLevel alert,
                unsigned long nowMs) {
  if (g_mode == ControlMode::MANUAL) {
    // Chế độ MANUAL bỏ qua khóa lỗi YF-S401 để tiện mồi nước hoặc test bơm thủ công
    writeRelayOutput(g_pumpActive);
    return;
  }

  // Đang khóa lỗi thì ngắt cứng bơm, chờ lệnh MQTT mới hoặc reset mạch
  if (g_health == PumpHealthState::FAULT_LOCKED) {
    g_pumpActive = false;
    writeRelayOutput(false);
    return;
  }

  // Tạm nghỉ sau lần phát hiện khô đầu tiên trước khi cho bơm thử chạy lại
  if (g_health == PumpHealthState::RETRY_WAIT) {
    g_pumpActive = false;
    writeRelayOutput(false);
    if (waterLevelCm <= PUMP_STOP_LEVEL_CM) {
      g_health = PumpHealthState::OK;
      g_retryCount = 0;
      Serial.println("[PUMP] Water level safe during retry wait -> fault cleared");
    } else if (nowMs - g_faultTriggeredMs >= PUMP_RETRY_COOLDOWN_MS) {
      g_health = PumpHealthState::OK;
      Serial.println("[PUMP] Retry cooldown elapsed -> re-enabling AUTO check");
    }
    return;
  }

  // Trạng thái OK ở chế độ AUTO: bật/tắt theo hysteresis + theo dõi lưu lượng đầu ra
  if (!g_pumpActive) {
    const bool slowDrainFlood =
        (waterLevelCm >= PUMP_START_LEVEL_CM) && (levelRateCmPerSec > -MIN_DRAIN_RATE_CM_S);
    const bool emergencyFlood =
        (alert == AlertLevel::DANGER) || (waterLevelCm >= LEVEL_DANGER_CM);

    if (slowDrainFlood || emergencyFlood) {
      g_pumpActive = true;
      g_pumpOnSinceMs = nowMs;
      g_lowFlowSinceMs = 0;
      Serial.println("[PUMP] AUTO ON -> priming grace started");
    }
  } else {
    if (waterLevelCm <= PUMP_STOP_LEVEL_CM) {
      g_pumpActive = false;
      g_retryCount = 0;
      g_lowFlowSinceMs = 0;
      Serial.println("[PUMP] AUTO OFF -> water level safe");
    } else if (nowMs - g_pumpOnSinceMs >= PUMP_PRIMING_GRACE_MS) {
      if (pumpOutletFlowLpm < PUMP_MIN_HEALTHY_FLOW_LPM) {
        if (g_lowFlowSinceMs == 0) {
          g_lowFlowSinceMs = nowMs;
        } else if (nowMs - g_lowFlowSinceMs >= PUMP_FAULT_CONFIRM_MS) {
          g_pumpActive = false;
          writeRelayOutput(false);
          g_faultTriggeredMs = nowMs;
          g_lowFlowSinceMs = 0;

          if (g_retryCount < PUMP_MAX_RETRIES) {
            g_retryCount++;
            g_health = PumpHealthState::RETRY_WAIT;
            Serial.printf("[PUMP] WARN: Low outlet flow (%.2f L/m) -> pump cut, retry %u/%u in %lu s\n",
                          pumpOutletFlowLpm,
                          g_retryCount,
                          PUMP_MAX_RETRIES,
                          PUMP_RETRY_COOLDOWN_MS / 1000UL);
          } else {
            g_health = PumpHealthState::FAULT_LOCKED;
            Serial.printf("[PUMP] FAULT LOCKED: Dry-run/pump fault persists (flow=%.2f L/m). Send MQTT command or reset.\n",
                          pumpOutletFlowLpm);
          }
          return;
        }
      } else {
        g_lowFlowSinceMs = 0;
        g_retryCount = 0;
      }
    }
  }

  writeRelayOutput(g_pumpActive);
}

bool pumpIsActive() {
  return g_pumpActive;
}

ControlMode pumpGetMode() {
  return g_mode;
}

bool pumpIsFaultLocked() {
  return g_health == PumpHealthState::FAULT_LOCKED;
}

PumpHealthState pumpGetHealthState() {
  return g_health;
}

#endif  // NODE_ROLE_FULL

#endif  // NODE_ROLE_FULL || NODE_ROLE_SENSOR_ONLY
