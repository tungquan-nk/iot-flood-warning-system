#include "config.h"

#if defined(NODE_ROLE_FULL) || defined(NODE_ROLE_SENSOR_ONLY)

#include "sensors.h"
#include <Arduino.h>
#include <math.h>

namespace {

// Lọc Kalman 1D để làm mượt khoảng cách từ HC-SR04 khi mặt nước gợn sóng
struct KalmanFilter1D {
  float q;
  float r;
  float x;
  float p;
  bool initialized;

  float update(float measurement) {
    if (!initialized) {
      x = measurement;
      p = 1.0f;
      initialized = true;
      return x;
    }
    p += q;
    const float k = p / (p + r);
    x += k * (measurement - x);
    p *= (1.0f - k);
    return x;
  }
};

struct LevelSample {
  unsigned long tsMs;
  float levelCm;
};

KalmanFilter1D g_distanceFilter = {
    KALMAN_PROCESS_NOISE_Q,
    KALMAN_MEASUREMENT_NOISE_R,
    0.0f,
    1.0f,
    false
};

float g_sampleBuffer[ULTRASONIC_SAMPLE_COUNT] = {0.0f};
uint8_t g_sampleIndex = 0;
uint8_t g_sampleFilled = 0;

LevelSample g_levelHistory[LEVEL_RATE_MAX_SAMPLES] = {};
uint8_t g_historyHead = 0;
uint8_t g_historyCount = 0;

float g_rawDistanceCm = TANK_HEIGHT_CM;
float g_medianDistanceCm = TANK_HEIGHT_CM;
float g_filteredDistanceCm = TANK_HEIGHT_CM;
float g_waterLevelCm = 0.0f;
float g_levelRateCmPerSec = 0.0f;
float g_pumpFlowLpm = 0.0f;
AlertLevel g_alertLevel = AlertLevel::NORMAL;
bool g_lastPingValid = false;
uint32_t g_ultrasonicTimeoutStreak = 0;

unsigned long g_lastSensorReadMs = 0;
unsigned long g_lastFlowCalcMs = 0;
unsigned long g_lastUltrasonicLogMs = 0;

#if defined(NODE_ROLE_FULL) && !USE_MOCK_SENSORS
volatile uint32_t g_flowPulseCount = 0;
portMUX_TYPE g_flowMux = portMUX_INITIALIZER_UNLOCKED;

// Ngắt đếm xung YF-S401, dùng portMUX tránh tranh chấp giữa ISR và loop
void IRAM_ATTR onFlowPulse() {
  portENTER_CRITICAL_ISR(&g_flowMux);
  g_flowPulseCount++;
  portEXIT_CRITICAL_ISR(&g_flowMux);
}
#endif

AlertLevel evaluateAlertLevel(float levelCm) {
  if (levelCm >= LEVEL_DANGER_CM) {
    return AlertLevel::DANGER;
  }
  if (levelCm >= LEVEL_WARNING_CM) {
    return AlertLevel::WARNING;
  }
  return AlertLevel::NORMAL;
}

// Lọc bỏ mẫu lỗi rồi lấy trung vị (tối đa 5 mẫu) để cắt gai nhiễu siêu âm
float computeMedianValid(const float* buf, uint8_t count) {
  float valid[ULTRASONIC_SAMPLE_COUNT];
  uint8_t validCount = 0;

  for (uint8_t i = 0; i < count; ++i) {
    if (buf[i] > 0.0f && buf[i] < 400.0f) {
      valid[validCount++] = buf[i];
    }
  }

  if (validCount == 0) {
    return -1.0f;
  }

  // Sắp xếp chèn vì mảng tối đa chỉ 5 phần tử
  for (uint8_t i = 1; i < validCount; ++i) {
    const float key = valid[i];
    int j = static_cast<int>(i) - 1;
    while (j >= 0 && valid[j] > key) {
      valid[j + 1] = valid[j];
      --j;
    }
    valid[j + 1] = key;
  }

  return valid[validCount / 2];
}

// Tính tốc độ dâng/rút mực nước (+dh/dt, cm/s) bằng hồi quy tuyến tính cửa sổ trượt 5s
float computeLevelRateCmPerSec(unsigned long nowMs) {
  if (g_historyCount < 4) {
    return 0.0f;
  }

  const uint8_t startIdx =
      (g_historyHead + LEVEL_RATE_MAX_SAMPLES - g_historyCount) % LEVEL_RATE_MAX_SAMPLES;

  bool hasT0 = false;
  unsigned long t0Ms = 0;
  unsigned long tLastMs = 0;
  uint8_t n = 0;
  double sumT = 0.0;
  double sumH = 0.0;
  double sumTT = 0.0;
  double sumTH = 0.0;

  for (uint8_t i = 0; i < g_historyCount; ++i) {
    const uint8_t idx = (startIdx + i) % LEVEL_RATE_MAX_SAMPLES;
    const LevelSample& s = g_levelHistory[idx];
    if (nowMs - s.tsMs > LEVEL_RATE_WINDOW_MS) {
      continue;
    }
    if (!hasT0) {
      hasT0 = true;
      t0Ms = s.tsMs;
    }
    tLastMs = s.tsMs;

    const double tSec = static_cast<double>(s.tsMs - t0Ms) / 1000.0;
    const double hCm = static_cast<double>(s.levelCm);
    sumT += tSec;
    sumH += hCm;
    sumTT += tSec * tSec;
    sumTH += tSec * hCm;
    n++;
  }

  // Cần tối thiểu 4 mẫu trải đều ít nhất 1.5s thì độ dốc mới đáng tin
  if (n < 4 || (tLastMs - t0Ms) < 1500UL) {
    return 0.0f;
  }

  const double nd = static_cast<double>(n);
  const double denom = nd * sumTT - sumT * sumT;
  if (denom <= 1e-6) {
    return 0.0f;
  }

  const float slopeCmPerSec = static_cast<float>((nd * sumTH - sumT * sumH) / denom);
  if (fabsf(slopeCmPerSec) < LEVEL_RATE_DEADBAND_CM_S) {
    return 0.0f;
  }

  // Dương = nước đang dâng (+dh/dt > 0), âm = nước đang rút (-dh/dt < 0)
  return slopeCmPerSec;
}

void recordLevelSample(unsigned long nowMs, float levelCm) {
  g_levelHistory[g_historyHead] = {nowMs, levelCm};
  g_historyHead = (g_historyHead + 1) % LEVEL_RATE_MAX_SAMPLES;
  if (g_historyCount < LEVEL_RATE_MAX_SAMPLES) {
    g_historyCount++;
  }
  g_levelRateCmPerSec = computeLevelRateCmPerSec(nowMs);
}

float pingUltrasonicCm() {
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_ULTRASONIC_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);

  const unsigned long durationUs = pulseIn(PIN_ULTRASONIC_ECHO, HIGH, ULTRASONIC_TIMEOUT_US);
  if (durationUs == 0) {
    return -1.0f;
  }
  // Vận tốc âm ~343 m/s -> 0.0343 cm/us, chia 2 vì sóng đi và về
  return (static_cast<float>(durationUs) * 0.0343f) * 0.5f;
}

}  // namespace

void sensorsInit() {
#if USE_MOCK_SENSORS
  Serial.println("[SENSORS] Mock sensor mode ENABLED");
#else
  pinMode(PIN_ULTRASONIC_TRIG, OUTPUT);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);
  // GPIO34 là chân input-only, tuyệt đối không dùng INPUT_PULLUP
  pinMode(PIN_ULTRASONIC_ECHO, INPUT);

#if defined(NODE_ROLE_FULL)
  pinMode(PIN_FLOW_SENSOR, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR), onFlowPulse, RISING);
#endif
#endif

  g_lastSensorReadMs = millis();
  g_lastFlowCalcMs = g_lastSensorReadMs;
  g_lastUltrasonicLogMs = g_lastSensorReadMs;
}

// In định kỳ số đo thô/lọc của HC-SR04 ra Serial để phục vụ cân chỉnh
static void logUltrasonicState(unsigned long nowMs) {
#if DEBUG_ULTRASONIC_LOG
  if (nowMs - g_lastUltrasonicLogMs < ULTRASONIC_LOG_INTERVAL_MS) {
    return;
  }
  g_lastUltrasonicLogMs = nowMs;

  if (!g_lastPingValid) {
    Serial.printf("[%s][HC-SR04] TIMEOUT / out-of-range (streak=%lu) | lastLevel=%.1fcm\n",
                  NODE_ID,
                  static_cast<unsigned long>(g_ultrasonicTimeoutStreak),
                  g_waterLevelCm);
    return;
  }

  Serial.printf("[%s][HC-SR04] raw=%.1fcm | med5=%.1fcm | kalman=%.1fcm | level=%.1fcm | rate=%+.2fcm/s | alert=%s\n",
                NODE_ID,
                g_rawDistanceCm,
                g_medianDistanceCm,
                g_filteredDistanceCm,
                g_waterLevelCm,
                g_levelRateCmPerSec,
                alertLevelToStr(g_alertLevel));
#else
  (void)nowMs;
#endif
}

void sensorsUpdate(unsigned long nowMs) {
  // Đọc HC-SR04 mỗi 250ms, còn lưu lượng YF-S401 chốt xung mỗi 1s (chỉ node_01)
#if USE_MOCK_SENSORS
  if (nowMs - g_lastSensorReadMs >= SENSOR_READ_INTERVAL_MS) {
    g_lastSensorReadMs = nowMs;
    const float phase = static_cast<float>(nowMs) * 0.0004f;
    const float level = 11.5f + 7.5f * sinf(phase);
    g_waterLevelCm = constrain(level, 0.0f, TANK_HEIGHT_CM);
    g_rawDistanceCm = TANK_HEIGHT_CM - g_waterLevelCm;
    g_medianDistanceCm = g_rawDistanceCm;
    g_filteredDistanceCm = g_rawDistanceCm;
    g_lastPingValid = true;
    g_ultrasonicTimeoutStreak = 0;
    g_alertLevel = evaluateAlertLevel(g_waterLevelCm);
    recordLevelSample(nowMs, g_waterLevelCm);

#if defined(NODE_ROLE_FULL)
    g_pumpFlowLpm = 2.20f;
#else
    g_pumpFlowLpm = 0.0f;
#endif
  }
  logUltrasonicState(nowMs);
#else
  if (nowMs - g_lastSensorReadMs >= SENSOR_READ_INTERVAL_MS) {
    g_lastSensorReadMs = nowMs;

    const float dist = pingUltrasonicCm();
    if (dist > 0.0f && dist < 400.0f) {
      g_lastPingValid = true;
      g_ultrasonicTimeoutStreak = 0;
      g_rawDistanceCm = dist;
      g_sampleBuffer[g_sampleIndex] = dist;
      g_sampleIndex = (g_sampleIndex + 1) % ULTRASONIC_SAMPLE_COUNT;
      if (g_sampleFilled < ULTRASONIC_SAMPLE_COUNT) {
        g_sampleFilled++;
      }

      const float medianDist = computeMedianValid(g_sampleBuffer, g_sampleFilled);
      if (medianDist > 0.0f) {
        g_medianDistanceCm = medianDist;
        const float filteredDist = g_distanceFilter.update(medianDist);
        g_filteredDistanceCm = filteredDist;
        const float level = TANK_HEIGHT_CM - filteredDist + WATER_LEVEL_OFFSET_CM;
        g_waterLevelCm = constrain(level, 0.0f, TANK_HEIGHT_CM);
        g_alertLevel = evaluateAlertLevel(g_waterLevelCm);
        recordLevelSample(nowMs, g_waterLevelCm);
      }
    } else {
      g_lastPingValid = false;
      g_ultrasonicTimeoutStreak++;
    }
  }

  logUltrasonicState(nowMs);

#if defined(NODE_ROLE_FULL)
  const unsigned long elapsedMs = nowMs - g_lastFlowCalcMs;
  if (elapsedMs >= FLOW_CALC_INTERVAL_MS) {
    uint32_t pulses = 0;
    portENTER_CRITICAL(&g_flowMux);
    pulses = g_flowPulseCount;
    g_flowPulseCount = 0;
    portEXIT_CRITICAL(&g_flowMux);

    g_lastFlowCalcMs = nowMs;
    const float freqHz = (static_cast<float>(pulses) * 1000.0f) / static_cast<float>(elapsedMs);
    g_pumpFlowLpm = freqHz / FLOW_CALIBRATION_FACTOR;
  }
#else
  g_pumpFlowLpm = 0.0f;
#endif
#endif
}

float sensorsGetWaterLevelCm() {
  return g_waterLevelCm;
}

float sensorsGetRawDistanceCm() {
  return g_rawDistanceCm;
}

float sensorsGetMedianDistanceCm() {
  return g_medianDistanceCm;
}

float sensorsGetFilteredDistanceCm() {
  return g_filteredDistanceCm;
}

float sensorsGetLevelRateCmPerSec() {
  return g_levelRateCmPerSec;
}

float sensorsGetPumpFlowLpm() {
  return g_pumpFlowLpm;
}

AlertLevel sensorsGetAlertLevel() {
  return g_alertLevel;
}

#endif  // NODE_ROLE_FULL || NODE_ROLE_SENSOR_ONLY
