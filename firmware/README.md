# Firmware ESP32 - Hệ thống Giám sát & Cảnh báo Ngập lụt (Nhóm 5)

## 1. Kiến trúc 3 Node & Phân công

Hệ thống vật lý gồm **3 ESP32 DevKit V1** giao tiếp qua **LoRa E32-TTL-100 (Transparent Mode, 9600 bps)**:

| Env PlatformIO | Node ID | Vai trò | Phần cứng | Phụ trách |
| :--- | :--- | :--- | :--- | :--- |
| `node1` | `node_01` | Node đo đầy đủ + Bơm | HC-SR04 (mực nước & tốc độ biến thiên `+dh/dt`) + YF-S401 (đầu ra bơm chống chạy khô) + Relay/Bơm + 3 LED (Đỏ/Vàng/Xanh) + LoRa E32 | TV1 |
| `node2` | `node_02` | Node đo mực nước & tốc độ biến thiên | HC-SR04 (`+dh/dt`) + 3 LED (Đỏ/Vàng/Xanh) + LoRa E32 | TV1 |
| `node3` | `gateway_01` | Gateway LoRa ↔ WiFi/MQTT | LoRa E32 + WiFi/MQTT | TV1 (LoRa) + **TV2 (WiFi/MQTT)** |
| `node3_mock` | `gateway_01` | Gateway giả lập đầu vào LoRa | Chỉ cần 1 ESP32 + USB (tự sinh gói `node_01` & `node_02` mỗi 2s) | **Dành cho TV2 code & test độc lập** |

> Để giả lập đủ **>= 10 điểm ngập** trên bản đồ cùng lúc với 2 node thật (`node_01`, `node_02`), chạy thêm script `backend/scripts/mock_nodes_fleet.py` trên máy tính/server.

---

## 2. Sơ đồ chân GPIO (Khớp `docs/circuit/node-1/2/3.ckt`)

| Thành phần | GPIO ESP32 | Node 1 | Node 2 | Node 3 | Ghi chú phần cứng |
| :--- | :--- | :---: | :---: | :---: | :--- |
| HC-SR04 `TRIG` / `ECHO` | `GPIO32` / `GPIO34` | ✓ | ✓ | — | `GPIO34` chỉ nhận input (không pull-up). **Nên gắn cầu phân áp 1kΩ / 2kΩ ở `ECHO` (5V → 3.3V)** khi chạy mạch thật. |
| YF-S401 `Signal` | `GPIO26` | ✓ | — | — | Gắn ở **đầu ra máy bơm** để phát hiện bơm hỏng / chạy khô (`IRAM_ATTR`, `INPUT_PULLUP`). |
| Relay 5V (Bơm) `IN` | `GPIO33` | ✓ | — | — | Mặc định `RELAY_ACTIVE_LOW = 0` (`config.h`). `AUTO` tự ngắt nếu lưu lượng đầu ra `< 0.30 L/phút`; `MANUAL` bỏ qua khóa để test/mồi bơm. |
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | ✓ | ✓ | — | `NORMAL`: Xanh, `WARNING`: Vàng, `DANGER`: Đỏ nháy 400ms; riêng Node 1 có thêm `FAULT_LOCKED`: Đỏ + Vàng nháy luân phiên 250ms. |
| LoRa E32 `M0` / `M1` | `GPIO22` / `GPIO21` | ✓ | ✓ | ✓ | Kéo `LOW`/`LOW` để chạy Transparent Mode (`AUX` không nối). |
| LoRa E32 `TXD` / `RXD` | `GPIO16 (RX2)` / `GPIO17 (TX2)` | ✓ | ✓ | ✓ | `Serial2` 9600-8N1 (`RX2 <- E32 TXD`, `TX2 -> E32 RXD`). |

---

## 3. Cấu hình WiFi & MQTT (`secrets.h`)

Sao chép file mẫu trước khi nạp cho `node3` hoặc `node3_mock`:

```powershell
cd firmware
Copy-Item include/secrets.example.h include/secrets.h
```

Mở `firmware/include/secrets.h` (đã được `.gitignore`) và điền:
- `SECRET_WIFI_SSID`, `SECRET_WIFI_PASSWORD` (WiFi 2.4 GHz)
- `SECRET_MQTT_BROKER_HOST`, `SECRET_MQTT_BROKER_PORT` (IPv4 LAN của máy chạy Mosquitto)
- `SECRET_MQTT_USERNAME`, `SECRET_MQTT_PASSWORD` (nếu broker yêu cầu xác thực)

Khi build trên CI không có `secrets.h`, `config.h` tự dùng giá trị placeholder an toàn để đảm bảo cả 4 môi trường vẫn biên dịch được.

---

## 4. Lệnh Build & Nạp với PlatformIO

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

## 5. Ghi chú kỹ thuật dành cho Thành viên 2 (MQTT trên Gateway)

1. `firmware/src/mqtt_client.cpp` dùng thư viện `256dpi/MQTT`: telemetry QoS 0; trạng thái node QoS 1 retained; subscribe command QoS 1. Gateway kiểm tra JSON và chỉ chuyển lệnh của `node_01` xuống LoRa.
2. Trạng thái các node đã thấy được lưu trong RAM kèm cờ `dirty` để gửi bù khi kết nối lại MQTT (nhưng tự hạ về `offline` nếu quá `NODE_OFFLINE_TIMEOUT_MS = 15s`).
3. Gateway có LWT retained riêng tại `flood_system/gateways/gateway_01/status` để tách biệt khỏi `/nodes/` và tránh backend tạo nhầm marker trên bản đồ.

---

## 6. Tham số hiệu chỉnh hiện hành (`firmware/include/config.h`)

Toàn bộ hằng số vật lý và ngưỡng điều khiển tập trung ở mục 4 trong `firmware/include/config.h`:
- `TANK_HEIGHT_CM` / `WATER_LEVEL_OFFSET_CM`: `node_01` = `15.6f` / `0.02f`, `node_02` = `9.1f` / `0.0f`.
- `KALMAN_PROCESS_NOISE_Q` / `KALMAN_MEASUREMENT_NOISE_R`: `0.10f` / `0.80f`.
- `LEVEL_RATE_DEADBAND_CM_S`: `0.08f` (`+dh/dt`, `> 0` nước dâng, `< 0` nước rút); `MIN_DRAIN_RATE_CM_S`: `0.10f`.
- Ngưỡng cảnh báo: `node_01` (`WARNING = 3.5f`, `DANGER = 7.5f`); `node_02` (`WARNING = 0.8f`, `DANGER = 1.5f`).
- Điều khiển bơm `AUTO`: bật ở `PUMP_START_LEVEL_CM = 7.5f`, tắt ở `PUMP_STOP_LEVEL_CM = 3.0f`; bảo vệ chạy khô YF-S401 (`PUMP_MIN_HEALTHY_FLOW_LPM = 0.30f`, mồi `5s`, xác nhận `3s`, nghỉ `30s`, tối đa `1` lần thử lại).
- Mực nước (`water_level_cm`) được làm tròn/hiển thị 1 chữ số thập phân toàn hệ thống; `level_rate_cm_s` và lưu lượng bơm nội bộ giữ 2 chữ số.
