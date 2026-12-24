# Kiến trúc hệ thống

Tài liệu này mô tả kiến trúc mức cao của hệ thống giám sát và cảnh báo ngập lụt. Hợp đồng trường dữ liệu chi tiết nằm tại [data_contract.md](data_contract.md); trạng thái công việc và các quyết định hiện hành nằm tại [WORKLOG.md](../WORKLOG.md).

## 1. Thành phần

```text
+----------------------+      LoRa E32      +----------------------+
| node_01              | <================> |                      |
| HC-SR04 + YF-S401    |                    | gateway_01           |
| + bơm + 3 LED (TV1)  |                    | LoRa + WiFi + MQTT   |
+----------------------+                    | (TV2)                |
                                            +----------+-----------+
+----------------------+      LoRa E32                 |
| node_02              | <================>            |
| HC-SR04 + 3 LED      |                               | MQTT
| (TV1)                |                               v
+----------------------+                 +----------------------+
                                         | Eclipse Mosquitto    |
                                         | TCP 1883             |
                                         +----------+-----------+
+----------------------+                            |
| node_03..node_10     | -------- MQTT -------------+
| Simulator trên máy   |                            |
+----------------------+                            v
                                         +----------------------+
                                         | Flask Backend        |
                                         | REST + MQTT + Socket |
                                         | SQLAlchemy           |
                                         +----------+-----------+
                                                    |
                              +---------------------+-------------------+
                              |                                         |
                              v                                         v
                     +-----------------+                         +----------------+
                     | SQLite          |                         | Socket.IO/FCM  |
                     | Node/Telemetry  |                         | Realtime/push  |
                     | Alert/User      |                         +-------+--------+
                     +-----------------+                                 |
                                                                         v
                                                               +----------------+
                                                               | Browser        |
                                                               | Leaflet/Chart  |
                                                               | (TV4)          |
                                                               +----------------+
```

## 2. Vai trò node

| Thành phần | Vai trò chính | Truyền dữ liệu |
|---|---|---|
| `node_01` | Đo mực nước (`water_level_cm`, 1 chữ số thập phân), tốc độ biến thiên (`level_rate_cm_s`, `+dh/dt`), YF-S401 đầu ra bơm chống chạy khô, điều khiển relay bơm & 3 LED | LoRa tới gateway (`2.5s + jitter`) |
| `node_02` | Đo mực nước (`water_level_cm`), tốc độ biến thiên (`level_rate_cm_s`), 3 LED cảnh báo | LoRa tới gateway (`2.8s + jitter`) |
| `gateway_01` | Chuyển telemetry LoRa sang MQTT và command MQTT xuống LoRa (`node_01`) | MQTT tới broker |
| `node_03..node_10` | Node giả lập cho demo >= 10 marker | MQTT trực tiếp |

Node vật lý trong backend được đánh dấu `is_virtual=false`. Node mô phỏng bằng `mock_nodes_fleet.py` nên được seed đúng metadata và gửi telemetry/status theo cùng topic với thiết bị thật.

## 3. Luồng telemetry

```text
ESP32 node
  -> đo HC-SR04 (250ms, lọc Trung vị 5 mẫu + Kalman 1D) & hồi quy trượt 5s (+dh/dt)
  -> riêng node_01: đọc YF-S401 đầu ra bơm (1s, ngắt ngoài) để bảo vệ chạy khô AUTO
  -> đóng gói LoRa ASCII có checksum XOR ($T,...*XX)
  -> gateway nhận & kiểm tra XOR
  -> publish flood_system/nodes/<node_id>/telemetry (QoS 0)
  -> Mosquitto
  -> Flask MqttManager._on_message
  -> telemetry_service.process_telemetry
  -> cập nhật Node, ghi TelemetryLog, ghi AlertLog nếu chuyển trạng thái
  -> emit Socket.IO & gửi FCM cho subscription phù hợp
```

Trạng thái `online`/`offline` của từng node dùng QoS 1 và retained message. Gateway có LWT riêng tại `flood_system/gateways/gateway_01/status` để backend không tạo nhầm marker trên bản đồ.

## 4. Luồng điều khiển bơm

```text
Dashboard / API client
  -> POST /api/nodes/<node_id>/command
  -> Flask kiểm tra mode AUTO/MANUAL
  -> publish MQTT /command QoS 1
  -> gateway nhận & lọc chỉ chuyển tiếp lệnh cho node_01
  -> đóng gói LoRa ($C,node_01,A|M,0|1*XX)
  -> node_01 nhận, xóa khóa lỗi (nếu có) và cập nhật relay bơm
  -> node_01 gửi telemetry mới phản ánh trạng thái bơm
```

Payload command:

```json
{"mode":"MANUAL","pump_command":true}
```

## 5. Luồng realtime và push

- REST được frontend dùng để tải dữ liệu ban đầu và lịch sử.
- Socket.IO được frontend dùng để nhận cập nhật tức thời.
- Room `node:<node_id>` giới hạn telemetry/pump update cho client đang xem node.
- `map_node_update` broadcast để cập nhật marker và summary.
- `new_alert` gửi cho room node và broadcast.
- FCM gửi theo `NodeSubscription`; điều kiện alert/pump tách bằng `notify_alert` và `notify_pump`.

## 6. Luồng dữ liệu database

```text
User
  1-n NodeSubscription n-1 Node

Node
  1-n TelemetryLog
  1-n AlertLog

FcmToken
  n-1 User (optional)
```

SQLite lưu:

- Trạng thái hiện tại trong `nodes`.
- Chuỗi đo trong `telemetry_logs`.
- Sự kiện cảnh báo/bơm/status trong `alert_logs`.
- Tài khoản và subscription trong `users`/`node_subscriptions`.
- FCM token trong `fcm_tokens`.

## 7. Node thật, node giả lập và nhân bản

- `MIRROR_TELEMETRY_TO_VIRTUAL_NODES=false` là giá trị mặc định.
- Khi chạy đội node riêng `node_03..node_10`, mỗi node publish telemetry/status bằng MQTT của chính nó.
- Chỉ khi chủ động bật biến môi trường này thành `true`, backend mới nhân bản telemetry sang các node `is_virtual=true` (chế độ demo cũ).

## 8. Thứ tự khởi chạy

1. Mosquitto khởi động và lắng nghe cổng `1883`.
2. Flask thực hiện migration schema (nếu DB cũ), tạo bảng, seed node và kết nối MQTT.
3. Thiết bị hoặc simulator publish retained online status.
4. Backend nhận telemetry và cập nhật SQLite.
5. Frontend tải REST rồi mở Socket.IO và join room khi chọn node.

## 9. Hạn chế hiện tại & hướng cải thiện

- Mosquitto demo đang bật `allow_anonymous true`; cần cấu hình tài khoản/ACL nếu triển khai ngoài mạng thử nghiệm.
- Các endpoint `POST /api/nodes` và `POST /api/nodes/<node_id>/command` hiện chưa bắt buộc Bearer auth.
- Backend chưa subscribe `flood_system/gateways/gateway_01/status` để tự đánh dấu node offline khi gateway mất nguồn.
- FCM chỉ gửi thông báo thật khi cấu hình `FIREBASE_CRED_PATH` hợp lệ (mặc định chạy mock log).
