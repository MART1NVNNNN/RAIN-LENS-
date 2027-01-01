# 🌧️ Rain Lens

![Rain Lens](rainlens-banner.jpg)

🌧️ Giọt mưa trên ống kính và đường ướt thật cho GTA VI trên PC (bản port chơi offline). Tác giả Martin Phạm.

🇬🇧 **[English](README.md)** · 🆓 Miễn phí · 📜 GPL-3.0

🖼️ *Ảnh bìa là mưa của mod vẽ lên một tấm hình thử, không phải ảnh chụp trong game.*

![Trong game](RainLens_1_night_city.jpg)

![Trong game](RainLens_2_night_stop.jpg)

![Trong game](RainLens_3_on_foot.jpg)

![Menu tiếng Việt](menu-vietnamese.png)

## ✨ Có gì trong mod

- 💧 **Giọt nước trên kính (Classic):** hạt nước trong như thủy tinh, bẻ cong cảnh phía sau, dính vào nhau, chảy xuống và để lại vệt.
- ⚪ **Kiểu NFS:** đĩa tròn to, mờ, lâu lâu hiện lên. Bật riêng hoặc chạy chung với giọt nước.
- 🏎️ **Chạy nhanh nước bị hút ra rìa:** giọt dài ra và bay từ giữa màn hình ra ngoài, càng nhanh càng mạnh.
- 🌈 **Tán sắc ánh sáng:** viền giọt nước tách màu như cầu vồng.
- 🛣️ **Đường ướt thật:** mặt đường sậm và bóng, có vũng nước, tạnh mưa thì khô từ từ.
- 🏠 **Có mái che là khô:** vào hầm, gara, trong nhà thì không có giọt mới.
- 🚗 **Chỉ hiện khi ngồi xe:** một nút bật tắt, ai thích đi bộ hình sạch thì bật.
- 🗺️ **Chừa bản đồ nhỏ:** không giọt nào đè lên bản đồ.
- 🌦️ **4 mức có sẵn:** GTA 5, Mưa nhẹ, Mưa lớn, Đua xe.
- 🎚️ **Hơn 40 mục chỉnh:** lượng mưa, cỡ giọt, khoảng cách, độ tròn, độ bẻ hình, lực hút, vệt nước, vũng nước, thời gian khô...
- 🖱️ **Menu riêng:** dùng chuột hoặc bàn phím, có tiếng Việt và tiếng Anh. Mở menu thì phím và chuột không lọt vào game.
- 🧩 **Không bắt buộc có ReShade:** có ReShade thì chạy bằng shader, không có thì mod tự vẽ.
- ⚡ **Nhẹ máy:** ghi file ở luồng riêng, không quét bộ nhớ game lúc đang chơi.

## 📋 Cần có

- 🎮 GTA VI bản Xbox **1.0.2.1** chạy trên một bản port PC
- 🪝 **[ViceHook](https://github.com/0x000NULL/vicehook/releases)** trong thư mục `mods` của game. Có Kerosene là có sẵn ViceHook
- 🤝 Hoặc **VISE** 1.2.5 trở lên, trong đó có sẵn ViceHook
- 🎨 ReShade: **không bắt buộc**

## 📥 Cách cài

1. 🛑 Tắt game và launcher.
2. 📦 Tải file zip ở **[Releases](https://github.com/MART1NVNNNN/RAIN-LENS-/releases/latest)** rồi giải nén hết.
3. ▶️ Chạy `INSTALL_RAINLENS.bat`. File này tự tìm game. Có nhiều bản thì gõ số của bản muốn cài.
4. 📂 Nếu không tìm thấy, kéo thư mục `mods` của game thả vào `INSTALL_RAINLENS.bat`.
5. 🌧️ Vào game bấm `Ctrl` + `\` để thấy mưa liền, rồi bấm `\` để mở menu.

- ✋ Cài tay: lấy trong file zip, chép `files/RainLens.asi` vào thư mục `mods` của game. Có ReShade thì chép thêm `files/RainLens.fx` vào `reshade-shaders/Shaders`.

## 🎮 Cách dùng

- ⌨️ `\` (nằm trên phím Enter): mở hoặc đóng menu
- 🌧️ `Ctrl` + `\`: bật hoặc tắt mưa thử, khỏi chờ trời mưa
- ↔️ Phím mũi tên hoặc chuột: chọn dòng và chỉnh. Kéo thanh trượt hoặc lăn chuột đều được
- 📑 `Tab`: sang trang khác
- 🔄 `Enter`: bật tắt, hoặc trả thanh trượt về mặc định
- ❌ `Backspace` hoặc nút X: đóng menu

## 💡 Nên biết

- ⏳ Mới vào game, mưa có thể hiện trễ khoảng 10 giây, vì mod đang tìm ReShade.
- 🛞 Vũng nước làm bánh xe bám kém đi một chút. Không thích thì giảm **Đường > Vũng nước**.
- 🎬 Nếu nhiệm vụ hoặc menu khác đang chỉnh độ ướt mặt đường, Rain Lens để yên cho nó.
- 👁️ Góc nhìn thứ nhất mặc định để sạch. Muốn có giọt thì bật **Chung > Hiện cả góc nhìn thứ nhất**.
- 🤝 Chơi với VISE và có bật tạo khung hình (Frame Generation): VISE phải vẽ vào hình của game cho mod này, nên có thể tự tắt tạo khung hình. Không thấy giọt nước thì đặt `frame_gen_compat = auto` trong `vise.ini`.
- 📝 Có lỗi thì gửi file `RainLens.log` trong thư mục `mods`.

## 🧪 Đã thử

| Bản port | Tình trạng |
|---|---|
| ✅ Tequila 1.1.0 | Đã chơi trong game, có ReShade |
| ✅ Suspect 3.1.1+ | Đã chơi trong game, không có ReShade |
| 🧪 Larp More Better, VODKA | Cài được, chưa chơi thử. Có thể cần ReShade |

## 🔄 Cập nhật, gỡ, quay về bản cũ

- 🔄 Cập nhật: chạy `INSTALL_RAINLENS.bat` của bản mới. Cài đặt giữ nguyên, bản cũ được lưu lại.
- 🗑️ Gỡ hoặc quay về bản trước: chạy `UNINSTALL_RAINLENS.bat` rồi gõ 1 hoặc 2.

## 💬 Hỗ trợ

- 💬 Hỏi đáp, báo lỗi: [Discord](https://discord.gg/yZSrn2qQXQ)
- ☕ Ủng hộ tác giả: [Ko-fi](https://ko-fi.com/mart1nvn)
- 🇻🇳 Ủng hộ từ Việt Nam: quét mã QR bên dưới bằng app ngân hàng
- 🙏 Ghi công: [CREDITS.md](CREDITS.md)

![Mã QR ủng hộ, dành cho người Việt Nam](qr-ung-ho.png)
