#ifndef PUMP_LED_H
#define PUMP_LED_H

#include "types.h"

// Trạng thái sức khỏe bơm dùng cho cơ chế chống chạy khô ở chế độ AUTO
enum class PumpHealthState : uint8_t {
  OK = 0,
  RETRY_WAIT = 1,
  FAULT_LOCKED = 2
};

inline const char* pumpHealthToStr(PumpHealthState state) {
  switch (state) {
    case PumpHealthState::RETRY_WAIT:
      return "RETRY_WAIT";
    case PumpHealthState::FAULT_LOCKED:
      return "FAULT_LOCKED";
    case PumpHealthState::OK:
    default:
      return "OK";
  }
}

// Điều khiển 3 LED cảnh báo (dùng chung cho node_01 và node_02)
void ledInit();
void ledUpdate(AlertLevel alert, bool pumpFaultLocked, unsigned long nowMs);

// Điều khiển relay bơm (chỉ biên dịch trên node_01)
#if defined(NODE_ROLE_FULL)
void pumpInit();
void pumpApplyCommand(const PumpCommand& cmd);
void pumpUpdate(float waterLevelCm,
                float levelRateCmPerSec,
                float pumpOutletFlowLpm,
                AlertLevel alert,
                unsigned long nowMs);

bool pumpIsActive();
ControlMode pumpGetMode();
bool pumpIsFaultLocked();
PumpHealthState pumpGetHealthState();
#endif

#endif  // PUMP_LED_H
