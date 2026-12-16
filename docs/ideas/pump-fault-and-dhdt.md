# Tái cấu trúc Đo Tốc độ Thoát nước ($\Delta h/\Delta t$) & Bảo vệ Chống Chạy Khô Máy bơm (YF-S401)

## Problem Statement
Làm thế nào để đo tốc độ dâng/thoát nước ổn định trực tiếp từ biến thiên mực nước ($\Delta h / \Delta t$) của cảm biến siêu âm HC-SR04 (giúp cả `node_01` và `node_02` đều đo được tốc độ thoát nước thực), đồng thời chuyển cảm biến lưu lượng YF-S401 sang đầu ra máy bơm để phát hiện chính xác bơm hỏng hoặc chạy khô mà không làm vỡ hợp đồng dữ liệu với TV2/TV3/TV4?

## Recommended Direction
Giữ nguyên 100% `docs/data_contract.md` và khung gói tin LoRa hiện tại (`$T,...*XX\n` / `$C,...*XX\n`) để không ảnh hưởng tiến độ các thành viên khác, nhưng nâng cấp triệt để ý nghĩa vật lý và logic điều khiển bên trong firmware:

1. **Tốc độ thoát nước (`flow_rate_lpm`) tính từ hồi quy tuyến tính $\Delta h / \Delta t$ (có dấu):**
   - Dùng cửa sổ trượt `DRAIN_RATE_WINDOW_MS = 5000 ms` (20 mẫu gần nhất ở chu kỳ `250 ms`) để tính độ dốc $\text{dh/dt}$ bằng bình phương tối thiểu, tránh khuếch đại nhiễu đạo hàm tức thời.
   - Quy đổi sang L/phút theo tiết diện bể: `flow_rate_lpm = (-slope_cm_per_min) * TANK_CROSS_SECTION_CM2 / 1000.0f` kèm deadband `0.5 cm/phút` triệt gợn sóng.
   - **Quy ước dấu:** giá trị dương (`> 0`) = nước đang rút/thoát; giá trị âm (`< 0`) = nước đang dâng lên. Cả `node_01` và `node_02` đều đo được chỉ số này.
2. **YF-S401 lắp ở đầu ra máy bơm để bảo vệ chạy khô / hỏng bơm (`node_01`):**
   - **Chế độ `AUTO`:** Sau khi bật bơm qua thời gian mồi nước `PUMP_PRIMING_GRACE_MS = 5000 ms`, nếu lưu lượng đầu ra YF-S401 `< 0.30 L/phút` liên tục trong `3000 ms` -> ngắt relay ngay lập tức. Cho phép tự thử lại tối đa `1` lần sau `30000 ms` (tránh bọt khí lúc mới chạy); nếu vẫn lỗi -> chuyển sang **`FAULT_LOCKED`**.
   - **Chế độ `MANUAL`:** Chủ động bỏ qua kiểm tra khóa lỗi YF-S401 (và xóa trạng thái `FAULT_LOCKED` khi nhận lệnh mới) để thuận tiện mồi nước hoặc test bơm trực tiếp khi demo.
   - **Báo lỗi tại chỗ trên 3 LED:** Khi `FAULT_LOCKED`, LED Đỏ (`GPIO5`) và Vàng (`GPIO18`) nháy **luân phiên nhanh 250ms** (phân biệt rõ với `DANGER` chỉ nháy Đỏ 400ms).

## Key Assumptions to Validate
- [ ] **Tiết diện bể giả lập (`TANK_CROSS_SECTION_CM2 = 600.0f`):** Cần đo lại đúng kích thước khay/bể nước thật và cập nhật vào `firmware/include/config.h`.
- [ ] **Ngưỡng lọc gợn sóng (`DRAIN_RATE_DEADBAND_CM_PER_MIN = 0.5f`) & cửa sổ `5s`:** Cần test thực nghiệm khi bơm chạy xem mặt nước dao động có làm sai lệch độ dốc hay không.
- [ ] **Thời gian mồi nước (`PUMP_PRIMING_GRACE_MS = 5000 ms`) & ngưỡng lưu lượng tối thiểu (`PUMP_MIN_HEALTHY_FLOW_LPM = 0.30f`):** Kiểm tra bơm mini 5V mất bao lâu để đẩy nước qua cánh quạt YF-S401.
- [ ] **Hiển thị số âm trên Dashboard (TV4):** Cần xác nhận biểu đồ Chart.js ở Frontend không cắt bỏ hoặc lỗi khi `flow_rate_lpm < 0` (lúc nước đang dâng).

## MVP Scope
- **Trong phạm vi:**
  - Cập nhật `firmware/include/config.h`, `sensors.h/.cpp`, `pump_led.h/.cpp`, `main.cpp`, `lora_comm.cpp` (phần mock), `firmware/README.md`.
  - Cập nhật `backend/scripts/mock_nodes_fleet.py` để 8 trạm giả lập cũng xuất `flow_rate_lpm` có dấu từ đạo hàm mực nước đồng bộ với mạch thật.
  - Cập nhật `WORKLOG.md` để bàn giao rõ quy ước số âm cho TV4 và checklist hiệu chỉnh cho TV1.
- **Ngoài phạm vi:**
  - Không thay đổi cấu trúc JSON/MQTT trong `docs/data_contract.md` hay khung gói tin LoRa.
  - Không sửa code core của TV3 (`backend/app/`).

## Not Doing (and Why)
- **Không thêm trường `pump_fault` vào MQTT JSON ngay lúc này** — tránh phá vỡ schema DB/API của TV3 và giao diện TV4 khi cận deadline tích hợp.
- **Không áp dụng khóa lỗi YF-S401 cho chế độ `MANUAL`** — giúp TV1/TV4 dễ dàng mồi nước hoặc ép chạy bơm thử nghiệm lúc demo mà không bị kẹt khóa an toàn.
- **Không gắn thêm còi buzzer hay cảm biến dòng điện** — tận dụng ngay 3 LED đơn sẵn có trên mạch `node-1.ckt` và YF-S401 để không phát sinh linh kiện/đổi sơ đồ chân.

## Open Questions
- Kích thước chính xác (dài × rộng hoặc đường kính) của bể chứa nước thực tế là bao nhiêu $\text{cm}^2$ để điền chuẩn vào `TANK_CROSS_SECTION_CM2`?
- Thời gian thực tế từ lúc đóng relay đến khi nước tới YF-S401 trên ống dẫn của sa bàn là bao nhiêu giây?
