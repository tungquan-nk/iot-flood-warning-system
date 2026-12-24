#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// --- 1. Vai trò node mặc định & cờ chạy giả lập ---
#if !defined(NODE_ROLE_FULL) && !defined(NODE_ROLE_SENSOR_ONLY) && !defined(NODE_ROLE_GATEWAY)
#define NODE_ROLE_FULL
#endif

#ifndef USE_MOCK_SENSORS
#define USE_MOCK_SENSORS 0
#endif

#ifndef USE_MOCK_LORA
#define USE_MOCK_LORA 0
#endif

// --- 2. Định danh node & chu kỳ gửi LoRa (thêm jitter để tránh đụng gói) ---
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

// --- 3. Sơ đồ chân GPIO (khớp docs/circuit/node-1/2/3.ckt) ---
// HC-SR04 (Node 1 & Node 2). Lưu ý: GPIO34 chỉ là ngõ vào (không có kéo lên nội),
// cần cầu phân áp 1k/2k ở chân ECHO để hạ áp từ 5V xuống 3.3V cho ESP32.
constexpr uint8_t PIN_ULTRASONIC_TRIG = 32;
constexpr uint8_t PIN_ULTRASONIC_ECHO = 34;

// Cảm biến lưu lượng YF-S401 gắn đầu ra bơm để phát hiện bơm chạy khô/hỏng (chỉ Node 1)
constexpr uint8_t PIN_FLOW_SENSOR = 26;

// Relay 1 kênh 5V điều khiển bơm mini (chỉ Node 1). Đổi thành 1 nếu relay kích mức LOW.
constexpr uint8_t PIN_PUMP_RELAY = 33;
#define RELAY_ACTIVE_LOW 0

// 3 LED cảnh báo dùng chung sơ đồ chân trên Node 1 & Node 2
constexpr uint8_t PIN_LED_RED = 5;
constexpr uint8_t PIN_LED_YELLOW = 18;
constexpr uint8_t PIN_LED_GREEN = 19;

// LoRa E32-TTL-100 chạy Transparent Mode (M0=LOW, M1=LOW, không nối chân AUX)
constexpr uint8_t PIN_LORA_M0 = 22;
constexpr uint8_t PIN_LORA_M1 = 21;
constexpr uint8_t PIN_LORA_RX = 16;  // RX2 của ESP32 nối TXD của E32
constexpr uint8_t PIN_LORA_TX = 17;  // TX2 của ESP32 nối RXD của E32
constexpr unsigned long LORA_BAUD_RATE = 9600UL;

// --- 4. Hiệu chỉnh cảm biến, bộ lọc & ngưỡng điều khiển ---
// Công thức mực nước: water_level_cm = TANK_HEIGHT_CM - filtered_distance_cm + WATER_LEVEL_OFFSET_CM
#if defined(NODE_ROLE_FULL)
constexpr float TANK_HEIGHT_CM = 15.6f;
constexpr float WATER_LEVEL_OFFSET_CM = 0.02f;
#elif defined(NODE_ROLE_SENSOR_ONLY)
constexpr float TANK_HEIGHT_CM = 9.1f;
constexpr float WATER_LEVEL_OFFSET_CM = 0.0f;
#else
constexpr float TANK_HEIGHT_CM = 15.5f;
constexpr float WATER_LEVEL_OFFSET_CM = 0.0f;
#endif

constexpr unsigned long ULTRASONIC_TIMEOUT_US = 25000UL;
constexpr uint8_t ULTRASONIC_SAMPLE_COUNT = 5;
constexpr unsigned long SENSOR_READ_INTERVAL_MS = 250UL;

// Bật/tắt log Serial để soi số đo HC-SR04 khi cân chỉnh (đặt 0 nếu muốn gọn log)
#ifndef DEBUG_ULTRASONIC_LOG
#define DEBUG_ULTRASONIC_LOG 1
#endif
constexpr unsigned long ULTRASONIC_LOG_INTERVAL_MS = 500UL;

// Kalman 1D cho khoảng cách siêu âm: R càng lớn thì càng mượt khi mặt nước gợn sóng bơm
constexpr float KALMAN_PROCESS_NOISE_Q = 0.10f;
constexpr float KALMAN_MEASUREMENT_NOISE_R = 0.80f;

// YF-S401 đầu ra bơm: theo datasheet F(Hz) ≈ 98 * Q(L/phút)
constexpr float FLOW_CALIBRATION_FACTOR = 98.0f;
constexpr unsigned long FLOW_CALC_INTERVAL_MS = 1000UL;

// Tốc độ thay đổi mực nước (+dh/dt, cm/s) tính bằng hồi quy trượt 5s
// Dương: nước đang dâng | Âm: nước đang rút
constexpr unsigned long LEVEL_RATE_WINDOW_MS = 5000UL;
constexpr uint8_t LEVEL_RATE_MAX_SAMPLES = 20;
constexpr float LEVEL_RATE_DEADBAND_CM_S = 0.08f;

// Ngưỡng cảnh báo ngập theo cm (Node 2 đặt cao hơn đáy hầm ~6 cm)
#if defined(NODE_ROLE_FULL)
constexpr float LEVEL_WARNING_CM = 3.5f;
constexpr float LEVEL_DANGER_CM = 7.5f;
#elif defined(NODE_ROLE_SENSOR_ONLY)
constexpr float LEVEL_WARNING_CM = 0.8f;
constexpr float LEVEL_DANGER_CM = 1.5f;
#else
constexpr float LEVEL_WARNING_CM = 3.0f;
constexpr float LEVEL_DANGER_CM = 8.0f;
#endif

// Ngưỡng bật/tắt bơm AUTO có độ trễ (hysteresis) tránh đóng ngắt relay liên tục
constexpr float PUMP_START_LEVEL_CM = 7.5f;
constexpr float PUMP_STOP_LEVEL_CM = 3.0f;
// Chỉ tự bật bơm nếu nước đang không rút nhanh hơn tốc độ này (cm/s)
constexpr float MIN_DRAIN_RATE_CM_S = 0.10f;

// Bảo vệ chạy khô/hỏng bơm bằng YF-S401 đầu ra (chỉ áp dụng ở chế độ AUTO)
constexpr float PUMP_MIN_HEALTHY_FLOW_LPM = 0.30f;
constexpr unsigned long PUMP_PRIMING_GRACE_MS = 5000UL;   // Chờ nước mồi khi bơm vừa chạy
constexpr unsigned long PUMP_FAULT_CONFIRM_MS = 3000UL;   // Lưu lượng thấp liên tục chừng này mới báo lỗi
constexpr unsigned long PUMP_RETRY_COOLDOWN_MS = 30000UL; // Nghỉ trước khi cho phép thử lại
constexpr uint8_t PUMP_MAX_RETRIES = 1;

// Chu kỳ nháy LED không chặn (ms)
constexpr unsigned long LED_DANGER_BLINK_MS = 400UL;
constexpr unsigned long LED_FAULT_BLINK_MS = 250UL;

// --- 5. Cấu hình WiFi & MQTT cho Gateway Node 3 (TODO [TV2]) ---
// Sao chép secrets.example.h -> secrets.h để điền thông tin WiFi/MQTT cục bộ (đã được .gitignore).
#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "YOUR_WIFI_SSID"
#endif
#ifndef SECRET_WIFI_PASSWORD
#define SECRET_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif
#ifndef SECRET_MQTT_BROKER_HOST
#define SECRET_MQTT_BROKER_HOST "192.168.1.100"
#endif
#ifndef SECRET_MQTT_BROKER_PORT
#define SECRET_MQTT_BROKER_PORT 1883
#endif
#ifndef SECRET_MQTT_USERNAME
#define SECRET_MQTT_USERNAME ""
#endif
#ifndef SECRET_MQTT_PASSWORD
#define SECRET_MQTT_PASSWORD ""
#endif

constexpr const char* WIFI_SSID = SECRET_WIFI_SSID;
constexpr const char* WIFI_PASSWORD = SECRET_WIFI_PASSWORD;

constexpr const char* MQTT_BROKER_HOST = SECRET_MQTT_BROKER_HOST;
constexpr uint16_t MQTT_BROKER_PORT = SECRET_MQTT_BROKER_PORT;
constexpr const char* MQTT_USERNAME = SECRET_MQTT_USERNAME;
constexpr const char* MQTT_PASSWORD = SECRET_MQTT_PASSWORD;
constexpr const char* MQTT_TOPIC_PREFIX = "flood_system/nodes";
// Tách topic sống/chết của gateway khỏi /nodes/ để backend không tạo nhầm marker ảo trên bản đồ
constexpr const char* MQTT_GATEWAY_STATUS_TOPIC = "flood_system/gateways/gateway_01/status";

#endif  // CONFIG_H
