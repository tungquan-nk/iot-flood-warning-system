# Firmware ESP32 - Hệ thống Giám sát & Cảnh báo Ngập lụt (Nhóm 5)

## 1. Kiến trúc 3 Node & Phân công

Hệ thống vật lý gồm **3 ESP32 DevKit V1** giao tiếp qua **LoRa E32-TTL-100 (Transparent Mode, 9600 bps)**:

| Env PlatformIO | Node ID | Vai trò | Phần cứng | Phụ trách |
| :--- | :--- | :--- | :--- | :--- |
| `node1` | `node_01` | Node đo đầy đủ + Bơm | HC-SR04 (mực nước & tốc độ thoát $\Delta h/\Delta t$) + YF-S401 (đầu ra bơm chống chạy khô) + Relay/Bơm + 3 LED (Đỏ/Vàng/Xanh) + LoRa E32 | TV1 |
| `node2` | `node_02` | Node đo mực nước & thoát nước | HC-SR04 (mực nước & tốc độ thoát $\Delta h/\Delta t$) + 3 LED (Đỏ/Vàng/Xanh) + LoRa E32 | TV1 |
| `node3` | `gateway_01` | Gateway LoRa ↔ WiFi/MQTT | LoRa E32 + WiFi/MQTT | TV1 (LoRa) + **TV2 (WiFi/MQTT)** |
| `node3_mock` | `gateway_01` | Gateway giả lập đầu vào LoRa | Chỉ cần 1 ESP32 + USB (tự sinh gói `node_01` & `node_02` mỗi 2s) | **Dành cho TV2 code & test ngay** |

> Lưu ý: Để giả lập đủ **>= 10 điểm ngập** trên bản đồ cùng lúc với 2 node thật (`node_01`, `node_02`), chạy thêm script `backend/scripts/mock_nodes_fleet.py` trên máy tính/server.

---

## 2. Sơ đồ chân GPIO (Khớp `docs/circuit/node-1/2/3.ckt`)

| Thành phần | GPIO ESP32 | Node 1 | Node 2 | Node 3 | Ghi chú phần cứng |
| :--- | :--- | :---: | :---: | :---: | :--- |
| HC-SR04 `TRIG` / `ECHO` | `GPIO32` / `GPIO34` | ✓ | ✓ | — | `GPIO34` chỉ nhận input (không pull-up). **Nên gắn cầu phân áp 1kΩ / 2kΩ ở `ECHO` (5V → 3.3V)** khi chạy mạch thật. |
| YF-S401 `Signal` | `GPIO26` | ✓ | — | — | Gắn ở **đầu ra máy bơm** để phát hiện bơm hỏng / chạy khô (`IRAM_ATTR`, `INPUT_PULLUP`). |
| Relay 5V (Bơm) `IN` | `GPIO33` | ✓ | — | — | Mặc định `RELAY_ACTIVE_LOW = 0` (`config.h`). `AUTO` tự ngắt nếu lưu lượng đầu ra `< 0.3 L/phút`; `MANUAL` bỏ qua khóa để test/mồi bơm. |
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | ✓ | ✓ | — | `NORMAL`: Xanh, `WARNING`: Vàng, `DANGER`: Đỏ nháy 400ms; riêng Node 1 có thêm `FAULT_LOCKED`: Đỏ + Vàng nháy luân phiên 250ms. |
| LoRa E32 `M0` / `M1` | `GPIO22` / `GPIO21` | ✓ | ✓ | ✓ | Kéo `LOW`/`LOW` để chạy Transparent Mode (`AUX` không nối). |
| LoRa E32 `TXD` / `RXD` | `GPIO16 (RX2)` / `GPIO17 (TX2)` | ✓ | ✓ | ✓ | `Serial2` 9600-8N1 (`RX2 <- E32 TXD`, `TX2 -> E32 RXD`). |

---

## 3. Lệnh Build & Nạp với PlatformIO

Chạy trong thư mục `firmware/`:

```powershell
# Build cả 4 môi trường
pio run

# Build & nạp riêng cho TV2 test không cần cảm biến/LoRa
pio run -e node3_mock -t upload
pio device monitor -b 115200

# Build & nạp cho từng mạch thật
pio run -e node1 -t upload
pio run -e node2 -t upload
pio run -e node3 -t upload
```

---

## 4. Hướng dẫn dành riêng cho Thành viên 2 (WiFi & MQTT trên Node 3)

TV2 **không cần chờ** cảm biến hay module LoRa hiệu chỉnh xong. Chỉ cần dùng đúng 2 file sau:

1. **`firmware/include/config.h` (Mục 5 — `TODO [TV2]`):** Điền `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT`.
2. **`firmware/src/mqtt_client.cpp` (`TODO [TV2]`):** Hoàn thiện 4 hàm:
   - `mqttInit(MqttCommandCallback onCommand)`: khởi tạo WiFi STA, `PubSubClient`, đăng ký callback nhận lệnh từ topic `flood_system/nodes/+/command`.
   - `mqttLoop()`: giữ kết nối WiFi + MQTT tự nối lại non-blocking (không dùng `delay()` dài), subscribe `flood_system/nodes/+/command` (QoS 1).
   - `mqttPublishTelemetry(const NodeTelemetry& data)`: đã dựng sẵn JSON chuẩn `docs/data_contract.md` -> chỉ cần gọi `g_mqttClient.publish(topic, payload)`.
   - `mqttPublishNodeStatus(const char* nodeId, bool online)`: đã dựng sẵn JSON `{"status":"online"|"offline"}` -> gọi `g_mqttClient.publish(topic, payload, true)` (`retain=true`).

Khi nhận bản tin JSON `{"mode":"MANUAL","pump_command":true}` từ topic `flood_system/nodes/<node_id>/command`, chỉ cần parse JSON và gọi `g_commandCallback(cmd)` — `main.cpp` sẽ tự đóng gói gửi tiếp qua LoRa tới `node_01`.

Để test ngay tại nhà với 1 board ESP32: nạp env `node3_mock` (`USE_MOCK_LORA=1`). Gateway sẽ tự sinh dữ liệu cho `node_01` và `node_02` mỗi 2 giây và gọi thẳng các hàm `mqttPublish*` của bạn!

---

## 5. Checklist Hiệu chỉnh Sau (Dành cho TV1 khi test bể nước thật)

Toàn bộ hằng số cần hiệu chỉnh đều gom tại mục `4` trong `firmware/include/config.h` kèm thẻ `// TODO [CALIBRATE]`:
- `TANK_HEIGHT_CM` & `WATER_LEVEL_OFFSET_CM`: đo chiều cao gắn cảm biến HC-SR04 so với đáy bể.
- `TANK_CROSS_SECTION_CM2` & `DRAIN_RATE_DEADBAND_CM_PER_MIN`: đo tiết diện mặt thoáng bể ($\text{cm}^2$) để quy đổi $-\Delta h/\Delta t$ ra `flow_rate_lpm` có dấu (`> 0` thoát nước, `< 0` nước dâng) trên cả `node_01` & `node_02`.
- `KALMAN_PROCESS_NOISE_Q` & `KALMAN_MEASUREMENT_NOISE_R`: tinh chỉnh độ mượt khi mặt nước gợn sóng.
- `FLOW_CALIBRATION_FACTOR`: cân chỉnh hệ số xung YF-S401 (`F = 98 * Q` mặc định) tại đầu ra máy bơm.
- `PUMP_MIN_HEALTHY_FLOW_LPM`, `PUMP_PRIMING_GRACE_MS`, `PUMP_FAULT_CONFIRM_MS`, `PUMP_RETRY_COOLDOWN_MS`: tinh chỉnh thời gian mồi nước và ngưỡng ngắt bảo vệ chạy khô trong chế độ `AUTO`.
- `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM`, `MIN_DRAIN_FLOW_LPM`, `RELAY_ACTIVE_LOW`.
