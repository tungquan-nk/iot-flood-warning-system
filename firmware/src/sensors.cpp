#include "config.h"

#if defined(NODE_ROLE_FULL) || defined(NODE_ROLE_SENSOR_ONLY)

#include "sensors.h"
#include <Arduino.h>
#include <math.h>

namespace {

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

LevelSample g_levelHistory[DRAIN_RATE_MAX_SAMPLES] = {};
uint8_t g_historyHead = 0;
uint8_t g_historyCount = 0;

float g_rawDistanceCm = TANK_HEIGHT_CM;
float g_waterLevelCm = 0.0f;
float g_drainRateLpm = 0.0f;
float g_pumpFlowLpm = 0.0f;
AlertLevel g_alertLevel = AlertLevel::NORMAL;

unsigned long g_lastSensorReadMs = 0;
unsigned long g_lastFlowCalcMs = 0;

#if defined(NODE_ROLE_FULL) && !USE_MOCK_SENSORS
volatile uint32_t g_flowPulseCount = 0;
portMUX_TYPE g_flowMux = portMUX_INITIALIZER_UNLOCKED;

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

  // Insertion sort on <= 5 elements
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

float computeDrainRateLpm(unsigned long nowMs) {
  if (g_historyCount < 4) {
    return 0.0f;
  }

  const uint8_t startIdx =
      (g_historyHead + DRAIN_RATE_MAX_SAMPLES - g_historyCount) % DRAIN_RATE_MAX_SAMPLES;

  bool hasT0 = false;
  unsigned long t0Ms = 0;
  unsigned long tLastMs = 0;
  uint8_t n = 0;
  double sumT = 0.0;
  double sumH = 0.0;
  double sumTT = 0.0;
  double sumTH = 0.0;

  for (uint8_t i = 0; i < g_historyCount; ++i) {
    const uint8_t idx = (startIdx + i) % DRAIN_RATE_MAX_SAMPLES;
    const LevelSample& s = g_levelHistory[idx];
    if (nowMs - s.tsMs > DRAIN_RATE_WINDOW_MS) {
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

  if (n < 4 || (tLastMs - t0Ms) < 1500UL) {
    return 0.0f;
  }

  const double nd = static_cast<double>(n);
  const double denom = nd * sumTT - sumT * sumT;
  if (denom <= 1e-6) {
    return 0.0f;
  }

  const double slopeCmPerSec = (nd * sumTH - sumT * sumH) / denom;
  const float dhPerMin = static_cast<float>(slopeCmPerSec * 60.0);
  if (fabsf(dhPerMin) < DRAIN_RATE_DEADBAND_CM_PER_MIN) {
    return 0.0f;
  }

  // Positive = water draining (-dh/dt > 0), Negative = water rising (-dh/dt < 0)
  return (-dhPerMin) * TANK_CROSS_SECTION_CM2 / 1000.0f;
}

void recordLevelSample(unsigned long nowMs, float levelCm) {
  g_levelHistory[g_historyHead] = {nowMs, levelCm};
  g_historyHead = (g_historyHead + 1) % DRAIN_RATE_MAX_SAMPLES;
  if (g_historyCount < DRAIN_RATE_MAX_SAMPLES) {
    g_historyCount++;
  }
  g_drainRateLpm = computeDrainRateLpm(nowMs);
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
  // Speed of sound ~343 m/s -> 0.0343 cm/us (round trip / 2)
  return (static_cast<float>(durationUs) * 0.0343f) * 0.5f;
}

}  // namespace

void sensorsInit() {
#if USE_MOCK_SENSORS
  Serial.println("[SENSORS] Mock sensor mode ENABLED");
#else
  pinMode(PIN_ULTRASONIC_TRIG, OUTPUT);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);
  // GPIO34 is input-only; never use INPUT_PULLUP
  pinMode(PIN_ULTRASONIC_ECHO, INPUT);

#if defined(NODE_ROLE_FULL)
  pinMode(PIN_FLOW_SENSOR, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR), onFlowPulse, RISING);
#endif
#endif

  g_lastSensorReadMs = millis();
  g_lastFlowCalcMs = g_lastSensorReadMs;
}

void sensorsUpdate(unsigned long nowMs) {
#if USE_MOCK_SENSORS
  if (nowMs - g_lastSensorReadMs >= SENSOR_READ_INTERVAL_MS) {
    g_lastSensorReadMs = nowMs;
    const float phase = static_cast<float>(nowMs) * 0.0004f;
    const float level = 11.5f + 7.5f * sinf(phase);
    g_waterLevelCm = constrain(level, 0.0f, TANK_HEIGHT_CM);
    g_rawDistanceCm = TANK_HEIGHT_CM - g_waterLevelCm;
    g_alertLevel = evaluateAlertLevel(g_waterLevelCm);
    recordLevelSample(nowMs, g_waterLevelCm);

#if defined(NODE_ROLE_FULL)
    g_pumpFlowLpm = 2.20f;
#else
    g_pumpFlowLpm = 0.0f;
#endif
  }
#else
  if (nowMs - g_lastSensorReadMs >= SENSOR_READ_INTERVAL_MS) {
    g_lastSensorReadMs = nowMs;

    const float dist = pingUltrasonicCm();
    if (dist > 0.0f && dist < 400.0f) {
      g_rawDistanceCm = dist;
      g_sampleBuffer[g_sampleIndex] = dist;
      g_sampleIndex = (g_sampleIndex + 1) % ULTRASONIC_SAMPLE_COUNT;
      if (g_sampleFilled < ULTRASONIC_SAMPLE_COUNT) {
        g_sampleFilled++;
      }

      const float medianDist = computeMedianValid(g_sampleBuffer, g_sampleFilled);
      if (medianDist > 0.0f) {
        const float filteredDist = g_distanceFilter.update(medianDist);
        const float level = TANK_HEIGHT_CM - filteredDist + WATER_LEVEL_OFFSET_CM;
        g_waterLevelCm = constrain(level, 0.0f, TANK_HEIGHT_CM);
        g_alertLevel = evaluateAlertLevel(g_waterLevelCm);
        recordLevelSample(nowMs, g_waterLevelCm);
      }
    }
  }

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

float sensorsGetDrainRateLpm() {
  return g_drainRateLpm;
}

float sensorsGetPumpFlowLpm() {
  return g_pumpFlowLpm;
}

AlertLevel sensorsGetAlertLevel() {
  return g_alertLevel;
}

#endif  // NODE_ROLE_FULL || NODE_ROLE_SENSOR_ONLY
