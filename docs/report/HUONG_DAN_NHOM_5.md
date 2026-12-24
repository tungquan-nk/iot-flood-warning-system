# Hướng dẫn viết báo cáo song song trong Git — Nhóm 5

Toàn bộ báo cáo LaTeX nằm trong `docs/report/` trong Git repo (`tungquan-nk/iot-flood-warning-system`) để cả 4 thành viên viết offline ngay cạnh mã nguồn, nhờ AI Agent đọc trực tiếp code + `WORKLOG.md`, đồng bộ qua Git và **không bắt buộc cài trình biên dịch LaTeX trên máy**.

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

## 2. Trạng thái & bảng phân công file `.tex` (khớp `AGENTS.md`)

| Vai trò | Phân hệ | File phụ trách | Trạng thái hiện tại |
| :--- | :--- | :--- | :--- |
| **Chung / Nhóm trưởng** | Bìa & Phần đầu | `Bia.tex`, `Chuong/0_1_De_tai_TN.tex`, `0_2`..`0_4` | `0_3` đã viết xong; `Bia.tex`/`0_1` chờ điền tên học phần, GVHD, họ tên/MSSV 4 TV |
| **Chung / Nhóm trưởng** | Mở đầu & Kiến trúc | `Chuong/1_Gioi_thieu_Khao_sat.tex`, `Chuong/2_Kien_truc_Hop_dong_Du_lieu.tex` | Đã viết xong (kèm sơ đồ TikZ kiến trúc 4 lớp); bảng phân công chờ điền tên/MSSV/% |
| **TV1** | Phần cứng, Sa bàn & Firmware Node 1/2 | `Chuong/3_TV1_CamBien_Bom.tex` | Đã viết xong (kèm công thức, TikZ FSM YF-S401, PA 1, RAM/Flash & 6 ảnh/sơ đồ) |
| **TV2** | Gateway Node 3 & MQTT | `Chuong/4_TV2_Mang_MQTT.tex` | Chờ TV2 hoàn thiện nội dung từ khung `% TODO [TV2]` |
| **TV3** | Backend Flask & CSDL | `Chuong/5_TV3_Backend_Flask.tex` | Chờ TV3 hoàn thiện nội dung từ khung `% TODO [TV3]` |
| **TV4** | Dashboard & App | `Chuong/6_TV4_Dashboard_App.tex` | Chờ TV4 hoàn thiện nội dung từ khung `% TODO [TV4]` |
| **Chung (4 người)** | Tích hợp, Ảnh SP, AI & Kết luận | `Chuong/7_Tich_hop_Ket_luan.tex`, `Chuong/Phu_luc_B.tex` | Đã viết xong (kèm ảnh sản phẩm thật, bảng AI & 4 bảng Use Case) |

---

## 3. Danh sách 9 hình ảnh đang hiển thị trong `docs/report/Hinhve/`

- **Sơ đồ mạch (3 ảnh PNG):** `tv1_mach_node1.png`, `tv1_mach_node2.png`, `tv2_mach_node3_gateway.png`
- **Ảnh chụp sản phẩm thật (6 ảnh JPG đã convert từ HEIC):**
  - `chung_sa_ban_tong_the.jpg` (Chương 7 — tổng thể sa bàn Fomex 5mm)
  - `chung_he_thong_lien_thong.jpg` (Chương 7 — sa bàn + Gateway Node 3 + Dashboard `localhost:5000`)
  - `tv1_khoang_mach_2node.jpg` (Chương 3 & 7 — 2 ESP32 + 2 LoRa E32 + 3 LED sáng xanh)
  - `tv1_cum_bom_yfs401.jpg` (Chương 3 & 7 — bơm 365 + YF-S401 đầu ra + Relay 5V)
  - `tv1_ham_chui_ong_hut.jpg` (Chương 3 — hầm chui `node_01`, silicon chống thấm & ống hút)
  - `tv1_can_canh_hcsr04.jpg` (Chương 3 — cận cảnh HC-SR04 trên tay vươn chữ L)

---

## 4. Quy tắc LaTeX để GitHub Actions luôn báo xanh

1. **Không dùng `\texttt{...}`:** Viết chữ thường bình thường (`DoAn.tex` đã cấu hình tự ngắt dòng mượt sau `\_` và `\emergencystretch=3em` để không tràn lề bảng).
2. **Thoát ký tự đặc biệt:**
   - Dấu gạch dưới `_` phải viết `\_` (VD: `node\_01`, `water\_level\_cm`).
   - Dấu `$` (VD: `\$T`, `\$C`), `%` (`\%`), `&` (`\&` ngoài cột bảng) phải có `\`.
3. **Không dán ký tự Unicode toán học (`→`, `↔`, `≥`, `×`, `Ω`)** ra ngoài comment `%`; dùng `$\rightarrow$`, `$\leftrightarrow$`, `$\ge$`, `$\times$`, `$\Omega$`.
4. **Chỉ sửa đúng file của mình** và **không commit file `.pdf` / `.aux` / `.log`** (`.gitignore` đã tự lọc).
