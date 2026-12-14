#include "config.h"

#if defined(NODE_ROLE_FULL)

#include "pump_led.h"
#include <Arduino.h>

namespace {

ControlMode g_mode = ControlMode::AUTO;
bool g_pumpActive = false;

unsigned long g_lastBlinkMs = 0;
bool g_dangerLedState = false;

void writeRelayOutput(bool active) {
#if RELAY_ACTIVE_LOW
  digitalWrite(PIN_PUMP_RELAY, active ? LOW : HIGH);
#else
  digitalWrite(PIN_PUMP_RELAY, active ? HIGH : LOW);
#endif
}

}  // namespace

void pumpLedInit() {
  // Set safe OFF state before configuring OUTPUT to avoid boot glitch
  writeRelayOutput(false);
  pinMode(PIN_PUMP_RELAY, OUTPUT);
  writeRelayOutput(false);

  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);

  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_LED_YELLOW, LOW);
  digitalWrite(PIN_LED_GREEN, HIGH);
}

void pumpApplyCommand(const PumpCommand& cmd) {
  g_mode = cmd.mode;
  if (g_mode == ControlMode::MANUAL) {
    g_pumpActive = cmd.pumpCommand;
    writeRelayOutput(g_pumpActive);
  }
}

void pumpUpdate(float waterLevelCm, float flowRateLpm, AlertLevel alert) {
  if (g_mode == ControlMode::AUTO) {
    if (!g_pumpActive) {
      const bool slowDrainFlood =
          (waterLevelCm >= PUMP_START_LEVEL_CM) && (flowRateLpm < MIN_DRAIN_FLOW_LPM);
      const bool emergencyFlood =
          (alert == AlertLevel::DANGER) || (waterLevelCm >= LEVEL_DANGER_CM);
      if (slowDrainFlood || emergencyFlood) {
        g_pumpActive = true;
      }
    } else {
      // Hysteresis stop threshold prevents dry-run and relay chatter
      if (waterLevelCm <= PUMP_STOP_LEVEL_CM) {
        g_pumpActive = false;
      }
    }
  }

  writeRelayOutput(g_pumpActive);
}

void ledUpdate(AlertLevel alert, unsigned long nowMs) {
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

bool pumpIsActive() {
  return g_pumpActive;
}

ControlMode pumpGetMode() {
  return g_mode;
}

#endif  // NODE_ROLE_FULL
