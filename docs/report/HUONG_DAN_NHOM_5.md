# Hướng dẫn viết báo cáo song song trong Git — Nhóm 5

Toàn bộ báo cáo LaTeX đã được đưa vào `docs/report/` trong Git repo (`tungquan-nk/iot-flood-warning-system`) để cả 4 thành viên viết offline ngay cạnh mã nguồn, nhờ AI Agent đọc trực tiếp code + `WORKLOG.md`, đồng bộ qua Git và **không bắt buộc cài trình biên dịch LaTeX trên máy**.

---

## 1. Quy trình làm việc hàng ngày (Không cần cài LaTeX!)

1. **Kéo code mới nhất:** `git pull origin main`
2. **Mở đúng file chương của mình** (xem bảng mục 2) trong VS Code / Antigravity / Cursor / Codex.
3. **Sửa nội dung & nhờ AI Agent hỗ trợ** dựa theo các thẻ `% TODO [TVx]`, sau đó rà soát lại số liệu thật của mình.
4. **Đẩy lên GitHub:** `git add docs/report/...` → `git commit -m "..."` → `git push`
5. **Tải bản PDF mới nhất sau ~1–2 phút:**
   - **Link tải trực tiếp luôn cập nhật (từ nhánh `main`):**
     https://github.com/tungquan-nk/iot-flood-warning-system/releases/download/report-latest/DoAn.pdf
   - Hoặc vào tab **Actions → Build LaTeX Report (DoAn.pdf)** để xem log lỗi biên dịch (nếu báo đỏ) và tải artifact `DoAn-PDF`.

> **Tùy chọn nếu muốn preview PDF offline tức thì (không bắt buộc):**
> - Cài **TinyTeX** (~150 MB) hoặc **MiKTeX** + extension VS Code **LaTeX Workshop**, mở `docs/report/DoAn.tex` và nhấn lưu.
> - Hoặc vào ngày cuối cùng trước khi nộp, nén thư mục `docs/report/` tải lên **Overleaf** (chọn compiler `pdfLaTeX`) để căn chỉnh vị trí ảnh/ngắt trang cho đẹp.

---

## 2. Bảng phân công file `.tex` (khớp `AGENTS.md`)

| Vai trò | Phân hệ | File phụ trách | Nội dung trọng tâm |
| :--- | :--- | :--- | :--- |
| **Chung / Nhóm trưởng** | Bìa & Phần đầu | `Bia.tex`, `Chuong/0_1_De_tai_TN.tex`, `0_2`..`0_4` | Học phần, GVHD, Họ tên + MSSV 4 thành viên, Tóm tắt |
| **Chung / Nhóm trưởng** | Mở đầu & Kiến trúc | `Chuong/1_Gioi_thieu_Khao_sat.tex`, `Chuong/2_Kien_truc_Hop_dong_Du_lieu.tex` | Phân công chi tiết (%), kiến trúc 4 lớp, khung LoRa `$T`/`$C` & MQTT Data Contract |
| **TV1** | Phần cứng, Sa bàn & Firmware Node 1/2 | `Chuong/3_TV1_CamBien_Bom.tex` | Sa bàn 100% Fomex 5mm, sơ đồ `node-1/2`, HC-SR04 + Median-5/Kalman, `+dh/dt`, YF-S401, Relay bơm, 3 LED đơn, PA 1 |
| **TV2** | Gateway Node 3 & MQTT | `Chuong/4_TV2_Mang_MQTT.tex` | Sơ đồ `node-3`, `256dpi/MQTT`, reconnect/LWT gateway, cầu nối LoRa ↔ MQTT, `node3_mock`, chẩn đoán TCP/WFP |
| **TV3** | Backend Flask & CSDL | `Chuong/5_TV3_Backend_Flask.tex` | Flask/Mosquitto/Docker, 6 bảng SQLite + `_migrate_schema()`, 14 REST endpoints, `node_02` thật, `mock_nodes_fleet.py` |
| **TV4** | Dashboard & App | `Chuong/6_TV4_Dashboard_App.tex` | UI/UX responsive, Leaflet ≥ 10 marker, Chart.js trục kép `+dh/dt`, Socket.IO, FCM |
| **Chung (4 người)** | Tích hợp, Ảnh SP, AI & Kết luận | `Chuong/7_Tich_hop_Ket_luan.tex`, `Chuong/Phu_luc_B.tex` | Kiểm thử liên thông, **Hình ảnh sản phẩm hoàn chỉnh**, **Ứng dụng công cụ AI**, Kết luận |

---

## 3. Danh sách hình ảnh trong `docs/report/Hinhve/`

### Đã copy sẵn & đang hiển thị trực tiếp
- `Hinhve/tv1_mach_node1.png` (Chương 3)
- `Hinhve/tv1_mach_node2.png` (Chương 3)
- `Hinhve/tv2_mach_node3_gateway.png` (Chương 4)

### Ảnh cần chụp bổ sung rồi bỏ dấu `%`
- **Chương 7 (bộ ảnh sản phẩm tập trung):** `chung_sa_ban_tong_the.jpg`, `chung_khoang_mach_3node.jpg`, `chung_cum_bom_cam_bien.jpg`, `chung_led_canh_bao.jpg`, `chung_dashboard_10node.png`.
- **Từng phân hệ (tùy chọn bổ sung minh chứng):** `tv1_log_serial_com7.png`, `tv2_log_mqtt_serial.png`, `tv3_test_api_db.png`, `tv4_dashboard_desktop.png`, `tv4_dashboard_mobile.png`.

---

## 4. Quy tắc LaTeX để GitHub Actions luôn báo xanh

1. **Không dùng `\texttt{...}`:** Viết chữ thường bình thường (`DoAn.tex` đã cấu hình tự ngắt dòng mượt sau `\_` và `\emergencystretch=3em` để không tràn lề bảng).
2. **Thoát ký tự đặc biệt:**
   - Dấu gạch dưới `_` phải viết `\_` (VD: `node\_01`, `water\_level\_cm`).
   - Dấu `$` (VD: `\$T`, `\$C`), `%` (`\%`), `&` (`\&` ngoài cột bảng) phải có `\`.
3. **Không dán ký tự Unicode toán học (`→`, `↔`, `≥`, `×`, `Ω`)** ra ngoài comment `%`; dùng `$\rightarrow$`, `$\leftrightarrow$`, `$\ge$`, `$\times$`, `$\Omega$`.
4. **Chỉ sửa đúng file của mình** và **không commit file `.pdf` / `.aux` / `.log`** (`.gitignore` đã tự lọc).
