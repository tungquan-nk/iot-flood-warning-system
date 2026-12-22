# WORKLOG — Nhật ký Kỹ thuật & Bàn giao Liên thành viên (Nhóm 5)

> **Dành cho AI Agent & Thành viên:** Hãy đọc kỹ mục **1** và **2** trước khi code, và **luôn ghi nối tiếp** vào mục **4** sau khi hoàn tất công việc để người pull code tiếp theo không bị mất ngữ cảnh.

---

## 1. Quyết định kiến trúc đã chốt (Source of Truth)

### 1.1. Kiến trúc tổng thể 3 Node LoRa + Đội node giả lập (>= 10 điểm ngập)
- **Mạng LoRa vật lý (3 ESP32 DevKit V1 + E32-TTL-100):**
  - `node_01` (env `node1`, `NODE_ROLE_FULL`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$) + YF-S401 (gắn **đầu ra bơm** giám sát bơm hỏng/chạy khô) + Relay/Bơm 5V + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32.
  - `node_02` (env `node2`, `NODE_ROLE_SENSOR_ONLY`): HC-SR04 (đo mực nước & tốc độ thoát $\Delta h/\Delta t$ có dấu) + 3 LED đơn (Đỏ/Vàng/Xanh) + LoRa E32 (`pump_active = false`).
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
| 3 LED Đỏ / Vàng / Xanh | `GPIO5` / `GPIO18` / `GPIO19` | `node1`, `node2` | Dùng chung sơ đồ chân giữa Node 1 & Node 2 (`NORMAL` Xanh / `WARNING` Vàng / `DANGER` Đỏ nháy 400ms; riêng Node 1 có thêm `FAULT_LOCKED`: Đỏ + Vàng nháy luân phiên 250ms). |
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
- [ ] Mở [firmware/include/config.h](firmware/include/config.h) mục 5 (`TODO [TV2]`): cập nhật `WIFI_SSID`, `WIFI_PASSWORD`, `MQTT_BROKER_HOST`, `MQTT_BROKER_PORT` theo mạng LAN & máy chạy Broker thực tế.
- [x] Mở [firmware/src/mqtt_client.cpp](firmware/src/mqtt_client.cpp): đã triển khai kết nối WiFi STA + `PubSubClient` non-blocking auto-reconnect, LWT riêng cho Gateway (`flood_system/gateways/gateway_01/status`), publish telemetry/status chuẩn `docs/data_contract.md`, và subscribe `flood_system/nodes/+/command` gọi `g_commandCallback(cmd)`.
- [ ] Nạp thử ngay với 1 ESP32 duy nhất bằng env `node3_mock`: `pio run -e node3_mock -t upload` (cần điền WiFi/IP Broker thật vào `config.h` trước khi nạp).

### Dành cho Thành viên 3 (Backend Flask)
- [x] **Đồng bộ `node_02` thành node thật:** Trong `backend/app/__init__.py`, đổi `node_02` sang `is_virtual=False` (vì `node_02` có mạch ESP32 + HC-SR04 + LoRa thật); seed cũng cập nhật bản ghi đã tồn tại.
- [x] **Tắt/giảm xung đột cơ chế nhân bản ảo khi chạy 10 node qua MQTT:** Đã thêm `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` mặc định trong [backend/app/config.py](backend/app/config.py); đoạn nhân bản legacy trong [backend/app/services/telemetry_service.py](backend/app/services/telemetry_service.py) chỉ chạy khi flag bật `true`, tránh ghi đè khi fleet `node_03`..`node_10` publish trực tiếp qua MQTT.
- [ ] **Test nhanh 10 node:** Khởi động Flask + Mosquitto rồi chạy:
  `python backend/scripts/mock_nodes_fleet.py --seed-api http://localhost:5000`

### Dành cho Thành viên 4 (Frontend Dashboard & App)
- [ ] Giao diện bản đồ cần hiển thị mượt **>= 10 marker** (`node_01`..`node_10`) với màu theo `alert_level` và trạng thái `online`/`offline`.
- [ ] **Hỗ trợ `flow_rate_lpm` có dấu trên Chart.js & thẻ hiển thị:** `flow_rate_lpm > 0` là tốc độ thoát nước, `flow_rate_lpm < 0` là nước đang dâng lên (nhắc bảo đảm trục Y của biểu đồ Chart.js không ép `min: 0` gây cắt đường đồ thị khi nước dâng). Lưu ý `node_02` nay cũng có `flow_rate_lpm` thật từ HC-SR04 (chỉ `pump_active = false`).

### Dành cho Thành viên 1 (Hiệu chỉnh phần cứng sau)
- [ ] Gắn cầu phân áp 1kΩ / 2kΩ cho chân `ECHO` HC-SR04 (`GPIO34`) trên `node_01` & `node_02`, lắp cảm biến lưu lượng YF-S401 vào **đầu ra máy bơm** trên `node_01`, và gắn thêm 3 LED (Đỏ `GPIO5`, Vàng `GPIO18`, Xanh `GPIO19` qua trở 330Ω) cho `node_02` (kèm cập nhật sơ đồ `docs/circuit/node-2.ckt` & `node-2.png` nếu cần).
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

### [2026-12-16 11:15] - [TV1 - Phần cứng & Firmware Cảm biến/Bơm/LoRa]
- **Mục tiêu:** Thêm 3 LED cảnh báo (`GPIO5` Đỏ, `GPIO18` Vàng, `GPIO19` Xanh) cho `node_02` với sơ đồ chân y hệt `node_01`, hiển thị đồng nhất 3 mức ngập `NORMAL`/`WARNING`/`DANGER`.
- **Đã thực hiện:**
  - Tách phần điều khiển LED (`ledInit`, `ledUpdate`) trong `firmware/include/pump_led.h` và `firmware/src/pump_led.cpp` ra khỏi phần Relay bơm (`pumpInit`, `pumpUpdate`, `pumpApplyCommand`) để `NODE_ROLE_SENSOR_ONLY` dùng chung logic LED mà không chạm `GPIO33` (Relay).
  - Cập nhật `firmware/src/main.cpp` gọi `pumpInit(); ledInit();` ở `node1` và `ledInit(); ledUpdate(alertLevel, false, nowMs);` ở `node2`.
  - Cập nhật chú thích chân trong `firmware/include/config.h`, `firmware/README.md` và `WORKLOG.md`.
- **File thay đổi:** `firmware/include/config.h`, `firmware/include/pump_led.h`, `firmware/src/pump_led.cpp`, `firmware/src/main.cpp`, `firmware/README.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run` (tại `firmware/`): **4/4 môi trường build thành công** (`node1`, `node2`, `node3`, `node3_mock` — 0 lỗi).
- **Lưu ý / Bàn giao tiếp:** TV1 nhớ cắm 3 LED + trở 330Ω vào `D5`/`D18`/`D19` trên mạch `node_02` và cập nhật `docs/circuit/node-2.ckt` / `node-2.png` khi rảnh.

### [2026-12-16 10:15] - [TV1 - Cơ khí & Thiết kế Sa bàn]
- **Mục tiêu:** Tinh chỉnh thiết kế sa bàn 3 node khắc phục các lỗi ở bản thảo Gemini web (thành cao thấp không đều, thiếu bản vẽ mặt cắt & bảng cắt từng mm, khoang đặt 4 breadboard quá bé/lơ lửng trên nước, đảo vai trò `node_01`/`node_02`, và nguy cơ nhiễu siêu âm giữa 2 HC-SR04).
- **Đã thực hiện:**
  - Chốt Phương án A khung chính **`500 × 280 × 160 mm`** (thành bao cao đồng đều `160 mm`), vật liệu **Fomex 5mm tự cắt tay + 1 tấm Mica trong 3mm mặt trước** lắp kiểu gờ chặn trong chống bung.
  - Bố trí **khoang kỹ thuật khô phía sau** (`490 × 102 × 155 mm`, có nắp tháo rời) chứa đủ 4 breadboard 400 lỗ ghép theo cạnh dài `82 mm` (`110 × 82 mm/node`, ESP32 cắm vắt ngang, còn dư `20 mm` chiều sâu & `~220 mm` chiều dài; tùy chọn khoét 2 khe USB `15 × 12 mm` trên `F2`) + Relay, và tách **Bơm 365 + YF-S401** ra **khay giá đỡ hông phải (`100 × 140 mm`)** hút qua lỗ `Ø7 mm` để tách biệt hoàn toàn với vi điều khiển.
  - Đặt 2 tay vươn chữ L gắn HC-SR04 ở cao độ `z_inner = 200 mm`, cách nhau **`340 mm`** (`node_02` trên đường cao `80 mm`, `node_01` trên hầm chui `0 mm`) nhằm triệt tiêu giao thoa sóng siêu âm và tránh vùng mù `20 mm`.
  - Tạo tài liệu đặc tả & bảng cắt chi tiết từng mm (`F1..F21`, `M1`) tại `docs/ideas/sa-ban-3d-spec.md`.
  - Tạo trình xem 3D tương tác (Three.js) + 3 bản vẽ mặt cắt kỹ thuật 2D (SVG) + bảng cắt in được tại `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Parse kiểm tra 3 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **3/3 SVG hợp lệ XML**.
  - Kiểm tra cú pháp 2 khối JavaScript trong `docs/sa-ban-3d-viewer.html` bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Chưa sửa `firmware/include/config.h`; sau khi TV1 cắt ghép xong sa bàn thật và đo lại thực tế, cần tách `TANK_HEIGHT_CM` (`node_01 ≈ 20.0f`, `node_02 ≈ 12.0f`) và hiệu chỉnh các ngưỡng `// TODO [CALIBRATE]` theo mục 6 của `docs/ideas/sa-ban-3d-spec.md`.

### [2026-12-16 11:35] - [TV1 - Cơ khí & Tối ưu Sa bàn Phương án A1]
- **Mục tiêu:** Đồng bộ việc `node_02` bổ sung 3 LED (`GPIO5/18/19`), tối ưu sa bàn để ngập đường trên `2 cm` chỉ tốn `< 5 lít` nước, bỏ cột LED rời (cắm thẳng LED trên breadboard), và nâng sàn khoang mạch khô để nhìn rõ LED cả 2 node.
- **Đã thực hiện:**
  - Chuyển sang **Phương án A1 (`500 × 240 × 120 mm` + khay bơm hông phải `100 × 120 mm`)**: hạ cao độ đường trên xuống `60 mm`, thành bao đồng đều `120 mm`, kênh nước rộng `120 mm` (2 HC-SR04 ở cao độ `160 mm`, vẫn cách nhau `340 mm`, vết nón góc rộng ±15° tối đa `85.7 mm < 120 mm`). Thể tích nước đạt **`1.87 L`** (mấp mé đường trên), **`3.05 L`** (ngập đường `2 cm`), **`4.22 L`** (ngập đường `4 cm`).
  - Bổ sung **sàn nâng khoang mạch khô `F21` (`490 × 102 mm`)** ở cao độ `z_inner = 80 mm` trên 4 chân đỡ `F22` (`102 × 75 mm`), tạo gầm giấu dây nguồn `75 mm` bên dưới và đưa 3 LED cắm thẳng trên breadboard lên ngang sát mép thành (`~105–113 mm`) để thấy rõ khi mở trần demo.
  - Cập nhật đồng bộ toàn bộ bảng cắt `F1..F22`, `M1`, 3 bản vẽ mặt cắt SVG 2D, mô hình 3D Three.js (hiển thị LIVE thể tích nước + 3 LED trên cả 2 breadboard) và sơ đồ cắt tối ưu trên **4 tấm Fomex `40 × 60 cm` (`600 × 400 mm`, 104k)** — cắt hết trên 3 tấm đầu với khe dao `5 mm`, dư nguyên 1 tấm dự phòng trong `docs/ideas/sa-ban-3d-spec.md` và `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra 4 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **4/4 SVG hợp lệ XML**, kiểm tra khớp thông số `500 × 240 × 120`, `3.05`, `F21`, `F22` trên cả 2 file.
  - Kiểm tra cú pháp 2 khối JavaScript trong `docs/sa-ban-3d-viewer.html` bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Chưa sửa `firmware/include/config.h`; sau khi TV1 cắt ghép xong sa bàn thật, cần tách `TANK_HEIGHT_CM` (`node_01 ≈ 16.0f`, `node_02 ≈ 10.0f`) và hiệu chỉnh các ngưỡng `// TODO [CALIBRATE]` theo mục 6 của `docs/ideas/sa-ban-3d-spec.md`.

### [2026-12-17 08:00] - [Codex - Rà soát Backend]
- **Mục tiêu:** Đồng bộ `node_02` trong backend với node ESP32 + cảm biến + LoRa thật theo hàng đợi bàn giao.
- **Đã thực hiện:** Seed node `node_02` dùng `is_virtual=False`, bỏ nhãn `(Node ảo)` khỏi mô tả vị trí và cập nhật các bản ghi `node_02` đã tồn tại khi backend khởi động.
- **File thay đổi:** `backend/app/__init__.py`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Chưa chạy kiểm thử/khởi động backend trong lượt này.
- **Lưu ý / Bàn giao tiếp:** Hạng mục đồng bộ `node_02` đã hoàn tất. Cơ chế nhân bản telemetry tới các node `is_virtual=True` vẫn là việc riêng trong handoff backend.

### [2026-12-17 08:07] - [Codex - Tài liệu Backend]
- **Mục tiêu:** Viết nội dung LaTeX cho phần TV3 về Backend Flask và cơ sở dữ liệu, dựa trên mã nguồn hiện tại và hướng dẫn báo cáo Nhóm 5.
- **Đã thực hiện:** Hoàn thiện chương gồm kiến trúc Flask, sáu bảng và quan hệ dữ liệu, luồng MQTT/telemetry, node thật/ảo, xác thực và FCM, REST API, Socket.IO, Docker và các kịch bản kiểm thử. Nêu rõ cơ chế nhân bản telemetry còn tồn tại và không khẳng định kiểm thử chưa chạy là đã đạt.
- **File thay đổi:** `docs/IoT_He_thong_canh_bao_ngap_lut/Chuong/5_TV3_Backend_Flask.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Đối chiếu nội dung với `HUONG_DAN_NHOM_5.md`, `WORKLOG.md`, `docs/data_contract.md` và mã nguồn Backend; chưa biên dịch LaTeX.
- **Lưu ý / Bàn giao tiếp:** Bổ sung ảnh chụp kiểm thử API/SQLite sau khi chạy kịch bản thực tế; xử lý riêng handoff về cơ chế nhân bản node ảo.

### [2026-12-17 08:26] - [Codex - Sửa cấu trúc chương LaTeX]
- **Mục tiêu:** Sửa hiện tượng tiêu đề chương TV3 bị tách khỏi nội dung và nội dung bị đánh số sang Chương 6.
- **Đã thực hiện:** Gỡ lệnh `\chapter` và nhãn chương trùng khỏi file TV3; tiêu đề chương đã được khai báo sẵn trong `DoAn.tex`, nên nội dung subfile bắt đầu trực tiếp bằng phần giới thiệu và các section.
- **File thay đổi:** `docs/IoT_He_thong_canh_bao_ngap_lut/Chuong/5_TV3_Backend_Flask.tex`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** Đối chiếu thứ tự trong `DoAn.tex` và các chương TV2/TV4; chưa biên dịch PDF do môi trường không có `pdflatex`.
- **Lưu ý / Bàn giao tiếp:** Biên dịch lại toàn bộ `DoAn.tex` trên Overleaf để xác nhận phân trang và số chương sau khi đồng bộ file.

### [2026-12-22 10:32] - [Codex - Tài liệu và triển khai kiến trúc cao]
- **Mục tiêu:** Bổ sung tài liệu kiến trúc/onboarding và xử lý xung đột nhân bản telemetry cho fleet node giả lập.
- **Đã thực hiện:**
  - Viết lại README gốc với mục tiêu, sơ đồ luồng, tài liệu liên quan, phân công TV1-TV4 và lệnh khởi chạy nhanh.
  - Thêm `backend/.env.example` và README frontend.
  - Thêm `docs/architecture.md` mô tả các thành phần, luồng MQTT/REST/Socket.IO/FCM, database và node thật/ảo.
  - Cập nhật `docs/data_contract.md` thêm endpoint hiện có, payload command, event node_status/command_ack và quy tắc node giả lập.
  - Thêm cấu hình `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` mặc định.
  - Gói cơ chế nhân bản legacy sau flag; khi chạy mặc định, telemetry mỗi node được giữ độc lập thay vì ghi đè vào node ảo.
- **File thay đổi:** `.gitignore`, `README.md`, `backend/.env.example`, `backend/README.md`, `backend/app/config.py`, `backend/app/mqtt_client.py`, `backend/app/services/telemetry_service.py`, `frontend/README.md`, `docs/architecture.md`, `docs/data_contract.md`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `python -m py_compile backend/app/config.py backend/app/mqtt_client.py backend/app/services/telemetry_service.py backend/run.py` — exit code 0.
- **Lưu ý / Bàn giao tiếp:** Khi demo fleet node riêng, giữ `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false`; bật `true` chỉ khi chủ động muốn duy trì behavior nhân bản legacy.
### [2026-12-19 18:35] - [TV1 - Cơ khí Sa bàn 100% Fomex 5mm]
- **Mục tiêu:** Bỏ tấm Mica 3mm mặt trước để làm 100% bằng Fomex 5mm (giảm chi phí nhưng vẫn giữ khả năng khoét cửa sổ gắn Mica sau này), đồng thời hiển thị tấm Fomex mặt trước hơi trong suốt trong trình xem 3D.
- **Đã thực hiện:**
  - Thay thế cụm gờ Mica (`F6/F7/F8`, `M1`) bằng 1 tấm thành trước Fomex 5mm `F6` (`500 × 115 mm` tại `y: 0..5 mm`), mở rộng kênh nước lên `123 mm` (`F9/F10/F12` chỉnh tương ứng thành `123 mm`; thể tích nước khi ngập đường `2 cm` là `3.12 lít`).
  - Đặt `F6` lên **Tấm 4 (`600 × 400 mm`)** trong sơ đồ cắt 4 tấm (vẫn dư mảng `600 × 280 mm` dự phòng), không phát sinh thêm chi phí vật liệu.
  - Cập nhật vật liệu thành trước trong `docs/sa-ban-3d-viewer.html` sang Fomex trắng hơi trong suốt (`opacity: 0.34`) để quan sát rõ nước, đường và dốc bên trong; đồng bộ 2D SVG Hình 2, Hình 3 và Tab 3.
- **File thay đổi:** `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra 4 khối SVG trong `docs/sa-ban-3d-viewer.html` bằng Python `xml.etree.ElementTree`: **4/4 SVG hợp lệ XML**, khớp thông số `123 mm`, `3.12`, `500 × 115` trên cả 2 file.
  - Kiểm tra cú pháp 2 khối JavaScript bằng `node --check` (Node v24.22.1): **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Nếu sau này muốn nâng cấp lên Mica trong suốt, chỉ cần khoét phần ruột `460 × 90 mm` trên tấm `F6` rồi dán Mica `480 × 105 mm` vào mặt trong.

### [2026-12-20 22:40] - [TV1 - Sách Hướng dẫn Lắp ráp kiểu LEGO]
- **Mục tiêu:** Tạo sách hướng dẫn lắp ráp trực quan từng bước giống sách LEGO cho bộ sa bàn 100% Fomex 5mm (`Set #05-A1`, `500 × 240 × 120 mm`).
- **Đã thực hiện:**
  - Tạo `docs/sa-ban-lego-manual.html` chạy hoàn toàn offline gồm: Trang bìa, Trang kiểm kê phôi có tick chọn (`F1..F22`), và **12 bước lắp ráp Isometric 3D → SVG chuẩn tỉ lệ thật** (mỗi bước có hộp linh kiện cần dùng, phần cũ xám nhạt, phần mới tô màu nổi bật kèm mũi tên đặt, ký hiệu Keo 502 / Silicon A500, lỗ khoan và lưu ý thao tác). Hỗ trợ 2 chế độ: **Xem toàn bộ để in A4/PDF** và **Xem từng bước (1 → 12)**.
  - Gắn liên kết chéo tới sách LEGO trong `docs/ideas/sa-ban-3d-spec.md` (đồng bộ mốc test nước `~4.3 lít`) và thanh điều hướng của `docs/sa-ban-3d-viewer.html`.
- **File thay đổi:** `docs/sa-ban-lego-manual.html`, `docs/ideas/sa-ban-3d-spec.md`, `docs/sa-ban-3d-viewer.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra cú pháp JS (`node --check`, Node v24.22.1) và chạy thử render toàn bộ **13 SVG Isometric** (trang bìa + 12 bước) trong Node: **13/13 SVG sinh polygon hợp lệ, 0 lỗi**.
  - Kiểm tra lại `4/4` SVG XML và 2 khối JS của `docs/sa-ban-3d-viewer.html`: **exit code 0**.
- **Lưu ý / Bàn giao tiếp:** Mở trực tiếp `docs/sa-ban-lego-manual.html` trên trình duyệt và bấm **In sách PDF / A4** để mang theo khi cắt dán thực tế.

### [2026-12-21 10:02] - [TV1 - Sửa lỗi thứ tự đè hình Isometric sách LEGO]
- **Mục tiêu:** Khắc phục lỗi các chi tiết bị vẽ đè lên nhau sai thứ tự chiều sâu trong `docs/sa-ban-lego-manual.html`.
- **Đã thực hiện:**
  - Sửa dấu trục X trong thuật toán sắp xếp chiều sâu (`boxBehind`/`aInFrontOf`) khớp với góc camera Trước–Phải–Trên (`+X, -Y, +Z`) và vẽ đúng mặt bên phải (`x + dx`) thay vì mặt trái bị khuất.
  - Bổ sung quy tắc ưu tiên vẽ cho sườn tam giác dưới dốc (`F13` trước `F12`) và phần đường/dốc chìm dưới nước (`F9/F12` trước `water`), đồng thời làm hơi trong suốt vách `F4/F5` ở Bước 8, 10, 11, 12 để nhìn rõ khoang mạch và 3 LED phía sau.
- **File thay đổi:** `docs/sa-ban-lego-manual.html`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:**
  - Kiểm tra cú pháp JS (`node --check`, Node v24.22.1) và kiểm tra thứ tự topological sort trên toàn bộ **12 bước + trang bìa**: **0 chu trình (0 cycles)**, toàn bộ 13 SVG render đúng thứ tự từ sau ra trước, dưới lên trên.

### [2026-12-22 12:55] - [TV1/TV2 - Kích hoạt WiFi/MQTT trên Gateway Node 3 để chạy thử `node3_mock`]
- **Mục tiêu:** Thay thế phần stub trong `firmware/src/mqtt_client.cpp` bằng kết nối WiFi + `PubSubClient` thật để chạy thử `node3_mock` (và sẵn sàng cho `node3`) kết nối tới Backend ở máy khác.
- **Đã thực hiện:**
  - Triển khai `mqttInit()`, `mqttLoop()`, `mqttIsConnected()`, `mqttPublishTelemetry()`, `mqttPublishNodeStatus()` trong `firmware/src/mqtt_client.cpp` dùng `WiFi` STA non-blocking và `PubSubClient` (buffer 512 byte).
  - Dùng LWT riêng cho gateway tại `flood_system/gateways/gateway_01/status` (retained `{"status":"offline"}` / `{"status":"online"}`) để không tạo nhầm marker ảo `gateway_01` trên bản đồ Backend (do Backend subscribe `flood_system/nodes/+/+`).
  - Subscribe `flood_system/nodes/+/command` (QoS 1), tách `node_id` từ topic, parse JSON `{"mode":"AUTO"|"MANUAL","pump_command":bool}` bằng `ArduinoJson` v7 và gọi `g_commandCallback(cmd)`.
- **File thay đổi:** `firmware/src/mqtt_client.cpp`, `WORKLOG.md`.
- **Kiểm chứng đã chạy:** `pio run -e node3 -e node3_mock` (tại `firmware/`): **2/2 môi trường build thành công** (`node3`, `node3_mock` — exit code 0).
- **Lưu ý / Bàn giao tiếp:** Trước khi bấm Upload `env:node3_mock`, điền `WIFI_SSID`, `WIFI_PASSWORD` (WiFi 2.4 GHz) và `MQTT_BROKER_HOST` (IPv4 LAN của máy chạy Backend/Mosquitto) vào mục 5 của `firmware/include/config.h`.
