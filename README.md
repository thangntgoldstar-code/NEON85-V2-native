# NEON85 — Bản C++ Native cho Powkiddy X55 (ROCKNIX / PortMaster)

Ứng dụng đồng hồ toàn màn hình 1280×720 phong cách 80s Neon Synthwave viết bằng **C++17 + SDL2 + OpenGL ES 2.0 (NanoVG + SDL2_mixer)**, tối ưu riêng cho chip RK3566 / Mali-G52 của **Powkiddy X55**.

## 1. Cách build tự động qua GitHub Actions
1. Tạo một repository mới trên GitHub và tải toàn bộ các file/thư mục bên trong gói này lên repo đó (bao gồm cả thư mục ẩn `.github/` và `.gitignore`).
2. Vào tab **Actions** trên GitHub → chọn workflow **Build NEON85 X55 PortMaster (ARM64)** → bấm **Run workflow** (hoặc tự động chạy ngay khi `git push`).
3. Khi build xong (~1–2 phút), tải artifact **NEON85-X55-PortMaster.zip**.

## 2. Cài đặt lên thẻ nhớ Powkiddy X55 (ROCKNIX)
Giải nén `NEON85-X55-PortMaster.zip` vào thư mục `/roms/ports/` trên thẻ nhớ để có cấu trúc:
```text
/roms/ports/
├── NEON85.sh
└── NEON85/
    ├── neon85
    ├── port.json
    ├── audio/
    │   ├── music/
    │   └── alarms/
    ├── fonts/
    └── data/      (tự động lưu toàn bộ cài đặt, báo thức, thành phố ngay tại đây)
```

## 3. Tự thêm Font chuẩn như bản Web (Khuyên dùng)
Xem chi tiết trong `fonts/HUONG_DAN_FONT.txt`. Chỉ cần copy đúng 8 file `.ttf` từ Google Fonts vào thư mục `NEON85/fonts/` để hiển thị chữ, số 80s và tiếng Việt có dấu sắc nét giống bản web 100%.

## 4. Tự thay Nhạc nền & Chuông báo thức
Xem chi tiết trong `audio/HUONG_DAN_THAY_NHAC.txt`. Copy file `.mp3`, `.ogg`, `.wav` hoặc `.m4a` vào `audio/music/` hoặc `audio/alarms/`. Nếu chưa có file, app tự phát nhạc Synth đa âm tích hợp.

## 5. Sạch sẽ tuyệt đối — Không sinh rác hệ thống
Mọi dữ liệu (`settings.json`, `alarms.json`, `world_cities.json`, `weather_loc.json`) đều lưu duy nhất trong thư mục `NEON85/data/`. Khi xóa thư mục `NEON85` và file `NEON85.sh`, hệ thống hoàn toàn sạch sẽ.
