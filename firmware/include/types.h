#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <string.h>

// Mức cảnh báo ngập gửi chung giữa LoRa, MQTT và Backend
enum class AlertLevel : uint8_t {
  NORMAL = 0,
  WARNING = 1,
  DANGER = 2
};

// Chế độ chạy máy bơm trên node_01
enum class ControlMode : uint8_t {
  AUTO = 0,
  MANUAL = 1
};

// Gói dữ liệu đo gửi từ node cảm biến về gateway
struct NodeTelemetry {
  char nodeId[16];
  float waterLevelCm;
  float levelRateCmPerSec;
  bool pumpActive;
  AlertLevel alertLevel;
};

// Lệnh điều khiển bơm nhận từ MQTT rồi chuyển tiếp qua LoRa
struct PumpCommand {
  char nodeId[16];
  ControlMode mode;
  bool pumpCommand;
};

// Chuyển đổi qua lại giữa enum và chuỗi/số cho log & khung LoRa
inline const char* alertLevelToStr(AlertLevel level) {
  switch (level) {
    case AlertLevel::WARNING:
      return "WARNING";
    case AlertLevel::DANGER:
      return "DANGER";
    case AlertLevel::NORMAL:
    default:
      return "NORMAL";
  }
}

inline AlertLevel alertLevelFromInt(int value) {
  switch (value) {
    case 1:
      return AlertLevel::WARNING;
    case 2:
      return AlertLevel::DANGER;
    case 0:
    default:
      return AlertLevel::NORMAL;
  }
}

inline const char* controlModeToStr(ControlMode mode) {
  return (mode == ControlMode::MANUAL) ? "MANUAL" : "AUTO";
}

inline ControlMode controlModeFromStr(const char* str) {
  if (str != nullptr && (strcmp(str, "MANUAL") == 0 || strcmp(str, "M") == 0)) {
    return ControlMode::MANUAL;
  }
  return ControlMode::AUTO;
}

#endif  // TYPES_H
