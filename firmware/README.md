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

1. Trong `firmware/include/config.h` mục 5, điền `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT` và tài khoản MQTT nếu broker yêu cầu. Địa chỉ broker phải truy cập được từ ESP32; không commit mật khẩu thật.
2. `firmware/src/mqtt_client.cpp` dùng thư viện `256dpi/MQTT`: telemetry QoS 0; trạng thái node QoS 1, retained; subscribe command QoS 1. Gateway kiểm tra JSON và chỉ chuyển lệnh của `node_01` xuống LoRa. Khoảng thử lại WiFi/MQTT được giới hạn, nhưng thao tác kết nối mạng vẫn có thể chờ timeout.
3. Trạng thái các node đã thấy được lưu trong RAM và gửi lại sau khi MQTT kết nối lại. Gateway có LWT retained riêng tại `flood_system/gateways/gateway_01/status` (backend hiện không theo dõi topic này); một MQTT client chỉ có một LWT, nên việc gateway mất nguồn **không tự chuyển trạng thái từng node thành offline**. Sau khi gateway khởi động lại, trạng thái retained cũ của các node chưa xuất hiện cũng chưa được tự xóa. Backend/nhóm cần thống nhất xử lý trạng thái các node trong hai trường hợp này.

Để test với một ESP32, nạp env `node3_mock` (`USE_MOCK_LORA=1`): bộ giả lập phát luân phiên hai node, tổng cộng một gói mỗi khoảng 2 giây (mỗi node khoảng 4 giây). Theo dõi các topic telemetry/status trên broker, gửi `{"mode":"MANUAL","pump_command":true}` tới `flood_system/nodes/node_01/command`, rồi thử mất và nối lại MQTT. Mock chỉ kiểm tra đường gửi lệnh tới LoRa giả lập, không xác nhận relay thật. Cần thử thêm với node và broker thực trước khi demo.

---

## 5. Checklist Hiệu chỉnh Sau (Dành cho TV1 khi test bể nước thật)

Toàn bộ hằng số cần hiệu chỉnh đều gom tại mục `4` trong `firmware/include/config.h` kèm thẻ `// TODO [CALIBRATE]`:
- `TANK_HEIGHT_CM` & `WATER_LEVEL_OFFSET_CM`: đo chiều cao gắn cảm biến HC-SR04 so với đáy bể.
- `LEVEL_RATE_DEADBAND_CM_S` & `MIN_DRAIN_RATE_CM_S`: tinh chỉnh ngưỡng lọc gợn sóng (`0.02 cm/s`) và tốc độ rút tối thiểu (`0.05 cm/s`) để quyết định bật bơm `AUTO`; chỉ số `level_rate_cm_s` tính theo `+dh/dt` (`> 0` nước dâng, `< 0` nước rút) trên cả `node_01` & `node_02`.
- `KALMAN_PROCESS_NOISE_Q` & `KALMAN_MEASUREMENT_NOISE_R`: tinh chỉnh độ mượt khi mặt nước gợn sóng.
- `FLOW_CALIBRATION_FACTOR`: cân chỉnh hệ số xung YF-S401 (`F = 98 * Q` mặc định) tại đầu ra máy bơm.
- `PUMP_MIN_HEALTHY_FLOW_LPM`, `PUMP_PRIMING_GRACE_MS`, `PUMP_FAULT_CONFIRM_MS`, `PUMP_RETRY_COOLDOWN_MS`: tinh chỉnh thời gian mồi nước và ngưỡng ngắt bảo vệ chạy khô trong chế độ `AUTO`.
- `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM`, `RELAY_ACTIVE_LOW`.
