# WORKLOG — Nhật ký Kỹ thuật & Bàn giao Liên thành viên (Nhóm 5)

> **Dành cho AI Agent & Thành viên:** Hãy đọc kỹ mục **1** và **2** trước khi code, và **luôn ghi nối tiếp** vào mục **4** sau khi hoàn tất công việc để người pull code tiếp theo không bị mất ngữ cảnh.

---

## 1. Quyết định kiến trúc đã chốt (Source of Truth)

### 1.1. Kiến trúc tổng thể 3 Node LoRa + Đội node giả lập (>= 10 điểm ngập)
- **Mạng LoRa vật lý (3 ESP32 DevKit V1 + E32-TTL-100):**
  - `node_01` (env `node1`, `NODE_ROLE_FULL`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$) + YF-S401 (gắn **đầu ra bơm** giám sát bơm hỏng/chạy khô) + Relay/Bơm 5V + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32.
  - `node_02` (env `node2`, `NODE_ROLE_SENSOR_ONLY`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$ có dấu) + LoRa E32 (`pump_active = false`).
  - `gateway_01` (env `node3`, `NODE_ROLE_GATEWAY`): Chỉ gắn LoRa E32, làm Gateway nhận gói LoRa từ `node_01` & `node_02` rồi kết nối WiFi/MQTT đẩy lên Broker (và chuyển tiếp lệnh điều khiển từ MQTT xuống `node_01` qua LoRa).
- **Mở rộng quy mô >= 10 điểm ngập trên bản đồ:**
  - Firmware `node3` giữ gọn nhẹ cho đúng 2 node thật (`node_01`, `node_02`).
  - Các điểm ngập mở rộng (`node_03`..`node_10`) chạy bằng script `backend/scripts/mock_nodes_fleet.py` trên máy tính/server, kết nối song song tới cùng MQTT Broker để Backend & Frontend nhận đủ **10 node độc lập** (có LWT online/offline và nhận lệnh command riêng từng node).

### 1.2. Sơ đồ chân GPIO (đã đối chiếu với `docs/circuit/node-1/2/3.ckt`)
| Chức năng | GPIO ESP32 | Áp dụng | Lưu ý phần cứng |
| :--- | :--- | :--- | :--- |
| HC-SR04 `TRIG` / `ECHO` | `GPIO32` / `GPIO34` | `node1`, `node2` | `GPIO34` input-only (không `INPUT_PULLUP`). Cần cầu phân áp 1kΩ/2kΩ ở `ECHO` (5V→3.3V) khi chạy thật. |
| YF-S401 `Signal` | `GPIO26` | `node1` | Ngắt ngoài `RISING`, `INPUT_PULLUP` — gắn ở **đầu ra máy bơm** để phát hiện bơm hỏng/chạy khô. |
| Relay 5V Bơm `IN` | `GPIO33` | `node1` | Mặc định `RELAY_ACTIVE_LOW = 0` (`config.h`). |
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | `node1` | Thực tế dùng 3 LED đơn theo mạch `node-1.ckt` (`FAULT_LOCKED`: Đỏ + Vàng nháy luân phiên 250ms). |
| LoRa E32 `M0` / `M1` | `GPIO22` / `GPIO21` | `node1`, `node2`, `node3` | Kéo `LOW`/`LOW` chạy Transparent Mode (`AUX` không nối). |
| LoRa E32 `TXD` / `RXD` | `GPIO16 (RX2)` / `GPIO17 (TX2)` | `node1`, `node2`, `node3` | UART2 `9600-8N1`. |

### 1.3. Giao thức LoRa E32 (Transparent Mode, gói < 50 byte)
- **Telemetry (`node_01`/`node_02` -> `gateway_01`):**
  `$T,<node_id>,<water_level_cm>,<flow_rate_lpm>,<pump_0_1>,<alert_0_1_2>*<XX>\n`
  *(Checksum `XX` = XOR 2 ký tự HEX viết hoa của phần chuỗi nằm giữa `$` và `*`).*
- **Command (`gateway_01` -> `node_01`):**
  `$C,<node_id>,<A|M>,<0|1>*<XX>\n`
- **Chống đụng độ:** `node_01` gửi mỗi `2500ms + jitter(0..150ms)`, `node_02` gửi mỗi `2800ms + jitter(0..250ms)`.

### 1.4. Đo tốc độ thoát nước ($\Delta h / \Delta t$) & Logic điều khiển/bảo vệ Bơm (`node_01`, `node_02`)
- **Đo tốc độ thoát nước (`flow_rate_lpm`):** Giữ nguyên tên trường trong `docs/data_contract.md`, nhưng cả `node_01` và `node_02` đều tính bằng **hồi quy tuyến tính cửa sổ trượt 5 giây** trên mực nước HC-SR04: `flow_rate_lpm = (-dh/dt [cm/phút]) * TANK_CROSS_SECTION_CM2 / 1000.0` (kèm deadband `0.5 cm/phút`). Giá trị **có dấu**: `> 0` là đang rút/thoát nước, `< 0` là nước đang dâng lên.
- **`AUTO` & Bảo vệ chạy khô (YF-S401 đầu ra bơm):**
  - Bật bơm khi `(water_level_cm >= PUMP_START_LEVEL_CM && drain_rate_lpm < MIN_DRAIN_FLOW_LPM)` **HOẶC** `water_level_cm >= LEVEL_DANGER_CM`. Tắt bơm khi `water_level_cm <= PUMP_STOP_LEVEL_CM`.
  - Sau `5s` mồi nước (`PUMP_PRIMING_GRACE_MS`), nếu YF-S401 `< 0.30 L/phút` liên tục `3s` -> tự ngắt bơm, chờ `30s` thử lại tối đa `1` lần. Nếu vẫn lỗi -> **`FAULT_LOCKED`** (tắt cứng relay, LED Đỏ + Vàng nháy luân phiên 250ms; mở khóa khi nhận lệnh MQTT mới hoặc reset ESP32).
- **`MANUAL`:** Ghi đè trực tiếp theo `pump_command` nhận từ MQTT → LoRa; **chủ động bỏ qua khóa lỗi YF-S401** (và xóa `FAULT_LOCKED`) để tiện mồi nước / test bơm thủ công khi demo.

---

## 2. Hàng đợi bàn giao (Handoff Queue)

### Dành cho Thành viên 2 (WiFi & MQTT trên Node 3)
- [ ] Mở [firmware/include/config.h](firmware/include/config.h) mục 5 (`TODO [TV2]`): cập nhật `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT`.
- [ ] Mở [firmware/src/mqtt_client.cpp](firmware/src/mqtt_client.cpp): hoàn thiện 4 hàm (`mqttInit`, `mqttLoop`, `mqttPublishTelemetry`, `mqttPublishNodeStatus`) theo khung JSON & topic đã dựng sẵn và đúng `docs/data_contract.md`.
- [ ] Nạp thử ngay với 1 ESP32 duy nhất bằng env `node3_mock`: `pio run -e node3_mock -t upload` (đã có dữ liệu LoRa giả lập cho `node_01` & `node_02` mỗi 2s, không phụ thuộc mạch cảm biến của TV1).
- [ ] Khi nhận command từ topic `flood_system/nodes/+/command`, parse JSON `{"mode":"AUTO"|"MANUAL","pump_command":bool}` và gọi `g_commandCallback(cmd)` để Gateway tự đẩy xuống LoRa.

### Dành cho Thành viên 3 (Backend Flask)
- [ ] **Đồng bộ `node_02` thành node thật:** Trong `backend/app/__init__.py`, đổi `node_02` từ `is_virtual=True` sang `is_virtual=False` (vì `node_02` có mạch ESP32 + HC-SR04 + LoRa thật).
- [ ] **Tắt/giảm xung đột cơ chế nhân bản ảo khi chạy 10 node qua MQTT:** Trong `backend/app/services/telemetry_service.py` (dòng 158–180), hiện mỗi gói telemetry thật đang tự nhân bản sang các `is_virtual=True`. Khi demo với `backend/scripts/mock_nodes_fleet.py` (`node_03`..`node_10` bắn trực tiếp lên Mosquitto Broker), cần bỏ hoặc thêm biến env tắt đoạn nhân bản đó để không ghi đè chéo giữa `node_01` và `node_02`.
- [ ] **Test nhanh 10 node:** Khởi động Flask + Mosquitto rồi chạy:
  `python backend/scripts/mock_nodes_fleet.py --seed-api http://localhost:5000`

### Dành cho Thành viên 4 (Frontend Dashboard & App)
- [ ] Giao diện bản đồ cần hiển thị mượt **>= 10 marker** (`node_01`..`node_10`) với màu theo `alert_level` và trạng thái `online`/`offline`.
- [ ] **Hỗ trợ `flow_rate_lpm` có dấu trên Chart.js & thẻ hiển thị:** `flow_rate_lpm > 0` là tốc độ thoát nước, `flow_rate_lpm < 0` là nước đang dâng lên (nhắc bảo đảm trục Y của biểu đồ Chart.js không ép `min: 0` gây cắt đường đồ thị khi nước dâng). Lưu ý `node_02` nay cũng có `flow_rate_lpm` thật từ HC-SR04 (chỉ `pump_active = false`).

### Dành cho Thành viên 1 (Hiệu chỉnh phần cứng sau)
- [ ] Gắn cầu phân áp 1kΩ / 2kΩ cho chân `ECHO` HC-SR04 (`GPIO34`) trên `node_01` & `node_02`, và lắp cảm biến lưu lượng YF-S401 vào **đầu ra máy bơm** trên `node_01`.
- [ ] Đo đạc thực tế trên mô hình bể nước và hiệu chỉnh các hằng số `// TODO [CALIBRATE]` trong [firmware/include/config.h](firmware/include/config.h): `TANK_HEIGHT_CM`, `WATER_LEVEL_OFFSET_CM`, `TANK_CROSS_SECTION_CM2`, `DRAIN_RATE_DEADBAND_CM_PER_MIN`, `KALMAN_PROCESS_NOISE_Q`, `KALMAN_MEASUREMENT_NOISE_R`, `FLOW_CALIBRATION_FACTOR`, `PUMP_MIN_HEALTHY_FLOW_LPM`, `PUMP_PRIMING_GRACE_MS`, `PUMP_FAULT_CONFIRM_MS`, `PUMP_RETRY_COOLDOWN_MS`, `LEVEL_WARNING_CM`, `LEVEL_DANGER_CM`, `PUMP_START_LEVEL_CM`, `PUMP_STOP_LEVEL_CM`, `MIN_DRAIN_FLOW_LPM`, `RELAY_ACTIVE_LOW`.

---

## 3. Mẫu ghi nhật ký cho AI Agent / Thành viên

```markdown
### [YYYY-MM-DD HH:MM] - [TVx - Tên/Vai trò]
- **Mục tiêu:** ...
- **Đã thực hiện:** ...
- **File thay đổi:** `path/to/file1`, `path/to/file2`
- **Kiểm chứng đã chạy:** (lệnh đã chạy và kết quả thực tế)
- **Lưu ý / Bàn giao tiếp:** ...
```

---

## 4. Nhật ký phiên làm việc

### [2026-12-14 22:45] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Dựng toàn bộ khung firmware 3 node LoRa E32, hoàn thiện lớp cảm biến + lọc nhiễu + bơm + LED + LoRa, tách ranh giới sạch cho TV2 làm WiFi/MQTT không phụ thuộc hiệu chỉnh cảm biến, bổ sung giả lập >= 10 node và worklog nhóm.
- **Đã thực hiện:**
  - Dời các file header rỗng sai vị trí từ `firmware/lib/*.h` sang `firmware/include/`, cấu hình 4 env PlatformIO (`node1`, `node2`, `node3`, `node3_mock`) trong `firmware/platformio.ini`.
  - Khai báo toàn bộ pinout theo `docs/circuit/node-1/2/3.ckt`, gom toàn bộ hằng số hiệu chỉnh (`// TODO [CALIBRATE]`) và thông số mạng cho TV2 (`// TODO [TV2]`) vào `firmware/include/config.h`, định nghĩa kiểu dữ liệu chuẩn trong `firmware/include/types.h`.
  - Triển khai `sensors.h/.cpp` (HC-SR04 non-blocking ring-buffer Median-5 + Kalman 1D, YF-S401 ISR `IRAM_ATTR` + `portMUX_TYPE`, hỗ trợ `USE_MOCK_SENSORS`).
  - Triển khai `pump_led.h/.cpp` (bơm `AUTO` kết hợp mực nước + lưu lượng với hysteresis + ghi đè `MANUAL`, 3 LED đơn `D5`/`D18`/`D19` nháy non-blocking).
  - Triển khai `lora_comm.h/.cpp` (E32 Transparent Mode 9600 bps, khung ASCII `< 50 byte` có checksum XOR, tích hợp `USE_MOCK_LORA` cho `node3_mock`).
  - Tạo giao diện stub `mqtt_client.h/.cpp` (dựng sẵn JSON đúng `docs/data_contract.md` với `ArduinoJson` v7 + `TODO [TV2]`), hoàn thiện `main.cpp` cho cả 3 vai trò (kèm theo dõi timeout online/offline tại Gateway), viết `firmware/README.md`.
  - Tạo script giả lập đội node `backend/scripts/mock_nodes_fleet.py` (mặc định mô phỏng 8 trạm Hà Nội `node_03`..`node_10` độc lập qua MQTT để đủ 10 node trên bản đồ).
  - Tạo `AGENTS.md` và `WORKLOG.md`.
- **File thay đổi:** `firmware/platformio.ini`, `firmware/include/config.h`, `firmware/include/types.h`, `firmware/include/sensors.h`, `firmware/include/pump_led.h`, `firmware/include/lora_comm.h`, `firmware/include/mqtt_client.h`, `firmware/src/sensors.cpp`, `firmware/src/pump_led.cpp`, `firmware/src/lora_comm.cpp`, `firmware/src/mqtt_client.cpp`, `firmware/src/main.cpp`, `firmware/README.md`, `backend/scripts/mock_nodes_fleet.py`, `AGENTS.md`, `WORKLOG.md` (và xóa `firmware/lib/config.h`, `firmware/lib/sensors.h`, `firmware/lib/mqtt_client.h`).
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
  - `python -m py_compile backend/scripts/mock_nodes_fleet.py`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** TV2 lấy code về dùng env `node3_mock` để code WiFi/MQTT ngay; TV3 kiểm tra mục bàn giao để tắt `is_virtual` cũ khi chạy `mock_nodes_fleet.py`.

### [2026-12-16 09:20] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Chuyển sang đo tốc độ thoát nước có dấu bằng biến thiên mực nước ($\Delta h/\Delta t$) trên cả `node_01` và `node_02`, và chuyển YF-S401 sang đầu ra máy bơm để phát hiện hỏng bơm/chạy khô trong chế độ `AUTO` mà không làm vỡ `docs/data_contract.md`.
- **Đã thực hiện:**
  - Lưu tài liệu tinh gọn ý tưởng tại `docs/ideas/pump-fault-and-dhdt.md`.
  - Cập nhật `firmware/include/config.h`: thêm các hằng số `// TODO [CALIBRATE]` cho hồi quy trượt $\Delta h/\Delta t$ (`TANK_CROSS_SECTION_CM2 = 600.0f`, `DRAIN_RATE_WINDOW_MS = 5000UL`, `DRAIN_RATE_DEADBAND_CM_PER_MIN = 0.5f`) và bảo vệ bơm (`PUMP_MIN_HEALTHY_FLOW_LPM = 0.30f`, `PUMP_PRIMING_GRACE_MS = 5000UL`, `PUMP_FAULT_CONFIRM_MS = 3000UL`, `PUMP_RETRY_COOLDOWN_MS = 30000UL`, `PUMP_MAX_RETRIES = 1`, `LED_FAULT_BLINK_MS = 250UL`).
  - Cập nhật `firmware/include/sensors.h` và `firmware/src/sensors.cpp`: tách `sensorsGetDrainRateLpm()` (hồi quy tuyến tính cửa sổ trượt 5s từ mực nước HC-SR04 có dấu) và `sensorsGetPumpFlowLpm()` (lưu lượng YF-S401 đầu ra bơm).
  - Cập nhật `firmware/include/pump_led.h` và `firmware/src/pump_led.cpp`: triển khai máy trạng thái bảo vệ chạy khô `OK -> RETRY_WAIT -> FAULT_LOCKED` trong chế độ `AUTO` (bỏ qua khóa lỗi ở chế độ `MANUAL` và tự mở khóa khi có lệnh MQTT mới), cùng tín hiệu LED Đỏ + Vàng nháy luân phiên 250ms khi `FAULT_LOCKED`.
  - Cập nhật `firmware/src/main.cpp`, `firmware/src/lora_comm.cpp` (mock generator `node3_mock`), `backend/scripts/mock_nodes_fleet.py` (xuất `flow_rate_lpm` có dấu từ đạo hàm mực nước), `firmware/README.md` và `WORKLOG.md`.
- **File thay đổi:** `docs/ideas/pump-fault-and-dhdt.md`, `firmware/include/config.h`, `firmware/include/sensors.h`, `firmware/src/sensors.cpp`, `firmware/include/pump_led.h`, `firmware/src/pump_led.cpp`, `firmware/src/main.cpp`, `firmware/src/lora_comm.cpp`, `backend/scripts/mock_nodes_fleet.py`, `firmware/README.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
  - `python -m py_compile backend/scripts/mock_nodes_fleet.py`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** `docs/data_contract.md` và khung LoRa giữ nguyên 100%, không ảnh hưởng TV2/TV3; riêng TV4 lưu ý `flow_rate_lpm` có thể mang giá trị âm khi nước đang dâng.
