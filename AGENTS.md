# AGENTS.md — Quy ước phối hợp đa AI Agent (Nhóm 5 - IoT Flood Warning System)

Tài liệu này áp dụng cho **mọi AI coding agent** (Antigravity, Cursor, Copilot, Claude, Codex...) của cả 4 thành viên khi làm việc trên repository `iot-flood-warning-system`.

## 1. Bắt buộc đọc trước khi sửa code
Trước khi lên kế hoạch hoặc chỉnh sửa bất kỳ file nào, agent **PHẢI** đọc:
1. [WORKLOG.md](WORKLOG.md) — nắm rõ các quyết định kiến trúc đã chốt, trạng thái hiện tại và danh sách đầu việc bàn giao giữa các thành viên (tránh suy diễn ngược lại hoặc sửa nhầm phần đã chốt).
2. [docs/data_contract.md](docs/data_contract.md) — hợp đồng dữ liệu MQTT / REST API / Socket.IO giữa Firmware, Backend và Frontend.

## 2. Phân quyền sở hữu module (Ownership Boundaries)
- **TV1 (Phần cứng & Firmware Cảm biến/Bơm/LoRa):**
  - `docs/circuit/`
  - `docs/report/Chuong/3_TV1_CamBien_Bom.tex` & ảnh `docs/report/Hinhve/tv1_*`
  - `firmware/include/config.h` (pinout & mục `TODO [CALIBRATE]`), `types.h`, `sensors.h`, `pump_led.h`, `lora_comm.h`
  - `firmware/src/sensors.cpp`, `pump_led.cpp`, `lora_comm.cpp`, `main.cpp`
- **TV2 (Firmware Mạng WiFi & MQTT trên Gateway Node 3):**
  - `docs/report/Chuong/4_TV2_Mang_MQTT.tex` & ảnh `docs/report/Hinhve/tv2_*`
  - `firmware/include/config.h` (chỉ mục 5: `TODO [TV2]` WiFi/MQTT) & `firmware/include/secrets.example.h` (`secrets.h` đã `.gitignore`)
  - `firmware/include/mqtt_client.h` & `firmware/src/mqtt_client.cpp`
  - Dùng env `node3_mock` (`USE_MOCK_LORA=1`) để phát triển độc lập không cần cảm biến/LoRa thật.
- **TV3 (Backend Python/Flask & Mosquitto):**
  - `docs/report/Chuong/5_TV3_Backend_Flask.tex` & ảnh `docs/report/Hinhve/tv3_*`
  - `backend/app/`, `backend/mosquitto/`, `backend/scripts/`
- **TV4 (Frontend Dashboard & Mobile Web/FCM):**
  - `docs/report/Chuong/6_TV4_Dashboard_App.tex` & ảnh `docs/report/Hinhve/tv4_*`
  - `frontend/`
- **Phần chung báo cáo (Nhóm trưởng điều phối):**
  - `docs/report/DoAn.tex`, `docs/report/Bia.tex`, `docs/report/Chuong/0_1..0_4`, `1_Gioi_thieu_Khao_sat.tex`, `2_Kien_truc_Hop_dong_Du_lieu.tex`, `7_Tich_hop_Ket_luan.tex`, `Phu_luc_B.tex`, ảnh `docs/report/Hinhve/chung_*`.

> **Quy tắc tôn trọng ranh giới:** Không tự ý sửa code thuộc phân hệ thành viên khác nếu chưa được yêu cầu; nếu cần thay đổi giao diện tiếp xúc (topic, payload, seed data, trạng thái ảo/thật), hãy ghi rõ vào mục **Hàng đợi bàn giao** trong `WORKLOG.md`.

## 3. Quy tắc bảo toàn cấu hình & Hợp đồng dữ liệu
1. **Không tự ý đổi chuẩn `docs/data_contract.md`** (tên topic MQTT, trường JSON, enum `"NORMAL" | "WARNING" | "DANGER"`, `"AUTO" | "MANUAL"`) nếu không cập nhật đồng bộ cả tài liệu và `WORKLOG.md`.
2. **Không xóa hoặc thay đổi ngầm các hằng số đánh dấu `// TODO [CALIBRATE]`** trong `firmware/include/config.h` và **không commit thông tin WiFi/MQTT thật** (điền vào `firmware/include/secrets.h` đã được `.gitignore`). Nếu có hiệu chỉnh thực nghiệm mới, phải ghi lại giá trị cũ/mới và lý do trong `WORKLOG.md`.
3. **Không bịa kết quả test/biên dịch:** Chỉ báo cáo pass khi đã thực sự chạy lệnh kiểm chứng sau lần sửa cuối cùng.
4. **Quy tắc soạn báo cáo LaTeX trong `docs/report/`:**
   - **Không dùng `\texttt{...}`** trong nội dung/bảng để tránh tràn lề; dùng chữ thường bình thường và thoát đúng ký tự đặc biệt (`\_`, `\$`, `\%`, `\&`, `\{`, `\}`).
   - **Không dán ký tự Unicode toán học** (`→`, `↔`, `≥`, `×`, `Ω`, `Δ`) ra ngoài comment `%`; dùng chế độ toán LaTeX (`$\rightarrow$`, `$\leftrightarrow$`, `$\ge$`, `$\times$`, `$\Omega$`).
   - **Không commit file rác biên dịch hay `.pdf`** (GitHub Actions `.github/workflows/build-report.yml` tự biên dịch và phát hành `DoAn.pdf`).

## 4. Bắt buộc cập nhật sau khi xong việc
Trước khi kết thúc phiên làm việc hoặc trước khi commit/push:
1. Thêm 1 mục mới vào phần **4. Nhật ký phiên làm việc** trong [WORKLOG.md](WORKLOG.md) theo đúng mẫu có sẵn (Ngày giờ, Thành viên, Tóm tắt thay đổi, File đã sửa, Kết quả kiểm chứng, Việc tiếp theo/Bàn giao).
2. Cập nhật trạng thái các mục liên quan trong phần **2. Hàng đợi bàn giao (Handoff Queue)** nếu đã xử lý xong.
