#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// ============================================================================
// 1. Node Role Fallback & Feature Flags
// ============================================================================
#if !defined(NODE_ROLE_FULL) && !defined(NODE_ROLE_SENSOR_ONLY) && !defined(NODE_ROLE_GATEWAY)
#define NODE_ROLE_FULL
#endif

#ifndef USE_MOCK_SENSORS
#define USE_MOCK_SENSORS 0
#endif

#ifndef USE_MOCK_LORA
#define USE_MOCK_LORA 0
#endif

// ============================================================================
// 2. Node Identifiers & LoRa Transmission Schedule
// ============================================================================
#if defined(NODE_ROLE_FULL)
constexpr const char* NODE_ID = "node_01";
constexpr unsigned long LORA_TX_INTERVAL_MS = 2500UL;
constexpr unsigned long LORA_TX_JITTER_MS = 150UL;
#elif defined(NODE_ROLE_SENSOR_ONLY)
constexpr const char* NODE_ID = "node_02";
constexpr unsigned long LORA_TX_INTERVAL_MS = 2800UL;
constexpr unsigned long LORA_TX_JITTER_MS = 250UL;
#elif defined(NODE_ROLE_GATEWAY)
constexpr const char* GATEWAY_ID = "gateway_01";
constexpr unsigned long NODE_OFFLINE_TIMEOUT_MS = 15000UL;
constexpr unsigned long MOCK_LORA_INTERVAL_MS = 2000UL;
constexpr uint8_t MAX_TRACKED_NODES = 8;
#endif

// ============================================================================
// 3. Hardware Pinout (Verified against docs/circuit/node-1/2/3.ckt)
// ============================================================================
// HC-SR04 Ultrasonic Sensor (Node 1 & Node 2)
// Note: GPIO34 is input-only (no internal pull-up).
// Hardware safety: use a 1kOhm / 2kOhm voltage divider on ECHO (5V -> 3.3V).
constexpr uint8_t PIN_ULTRASONIC_TRIG = 32;
constexpr uint8_t PIN_ULTRASONIC_ECHO = 34;

// YF-S401 Water Flow Sensor (Node 1 only)
constexpr uint8_t PIN_FLOW_SENSOR = 26;

// 1-Channel 5V Relay Module for Mini Water Pump (Node 1 only)
constexpr uint8_t PIN_PUMP_RELAY = 33;
// TODO [CALIBRATE]: Set to 1 if relay module jumper is set to Active-LOW
#define RELAY_ACTIVE_LOW 0

// 3 Discrete Warning LEDs (Node 1 only)
constexpr uint8_t PIN_LED_RED = 5;
constexpr uint8_t PIN_LED_YELLOW = 18;
constexpr uint8_t PIN_LED_GREEN = 19;

// LoRa E32-TTL-100 (UART2 Transparent Mode: M0=LOW, M1=LOW; AUX not wired)
constexpr uint8_t PIN_LORA_M0 = 22;
constexpr uint8_t PIN_LORA_M1 = 21;
constexpr uint8_t PIN_LORA_RX = 16;  // ESP32 RX2 <- E32 TXD
constexpr uint8_t PIN_LORA_TX = 17;  // ESP32 TX2 -> E32 RXD
constexpr unsigned long LORA_BAUD_RATE = 9600UL;

// ============================================================================
// 4. Sensor Calibration, Filtering & Control Thresholds (TODO [CALIBRATE])
// ============================================================================
// Ultrasonic water level calculation:
// water_level_cm = TANK_HEIGHT_CM - filtered_distance_cm + WATER_LEVEL_OFFSET_CM
// TODO [CALIBRATE]: Measure exact sensor mounting height above tank bottom
constexpr float TANK_HEIGHT_CM = 25.0f;
// TODO [CALIBRATE]: Fine zero-offset adjustment after physical assembly
constexpr float WATER_LEVEL_OFFSET_CM = 0.0f;

constexpr unsigned long ULTRASONIC_TIMEOUT_US = 25000UL;
constexpr uint8_t ULTRASONIC_SAMPLE_COUNT = 5;
constexpr unsigned long SENSOR_READ_INTERVAL_MS = 250UL;

// 1D Kalman Filter tuning for ultrasonic distance
// TODO [CALIBRATE]: Tune Q and R against real water ripples
constexpr float KALMAN_PROCESS_NOISE_Q = 0.05f;
constexpr float KALMAN_MEASUREMENT_NOISE_R = 0.8f;

// YF-S401 Water Flow Sensor: nominal F(Hz) = 98 * Q(L/min)
// TODO [CALIBRATE]: Calibrate factor with known water volume & stopwatch
constexpr float FLOW_CALIBRATION_FACTOR = 98.0f;
constexpr unsigned long FLOW_CALC_INTERVAL_MS = 1000UL;

// Flood Alert Thresholds (cm)
// TODO [CALIBRATE]: Adjust warning/danger water levels for physical tank scale
constexpr float LEVEL_WARNING_CM = 12.0f;
constexpr float LEVEL_DANGER_CM = 16.0f;

// Automatic Pump Hysteresis & Drain Thresholds
// TODO [CALIBRATE]: Adjust pump start/stop hysteresis & minimum drain flow rate
constexpr float PUMP_START_LEVEL_CM = 12.0f;
constexpr float PUMP_STOP_LEVEL_CM = 9.0f;
constexpr float MIN_DRAIN_FLOW_LPM = 0.8f;

// Danger LED blink interval (non-blocking)
constexpr unsigned long LED_DANGER_BLINK_MS = 400UL;

// ============================================================================
// 5. WiFi & MQTT Configuration for Gateway Node 3 (TODO [TV2])
// ============================================================================
// TODO [TV2]: Replace with local WiFi credentials and Mosquitto Broker IP
constexpr const char* WIFI_SSID = "YOUR_WIFI_SSID";
constexpr const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

constexpr const char* MQTT_BROKER_HOST = "192.168.1.100";
constexpr uint16_t MQTT_BROKER_PORT = 1883;
constexpr const char* MQTT_USERNAME = "";
constexpr const char* MQTT_PASSWORD = "";
constexpr const char* MQTT_TOPIC_PREFIX = "flood_system/nodes";

#endif  // CONFIG_H
