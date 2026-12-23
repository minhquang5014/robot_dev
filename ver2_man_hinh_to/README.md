# ver2 — màn hình to: trạng thái bring-up

Cập nhật: **23/12/2026**, phiên tối.

Mạch đã mount xong, đã nạp firmware, đã vào WiFi, và **vòng thoại khép kín đã chạy
thông một lần**. Phần còn lại là hai lỗi chặn, cả hai đều **không nằm ở mã nguồn**.

---

## 1. Kết quả lớn nhất của phiên: vòng khép kín đã thông

Lúc 16:15 server ghi:

```
>> tra loi [confused] 'Cậu nói lẫn cấn quá trời.'          <- robot NÓI RA
VAD: san 12  trung vi 14  dinh 5101 | nguong 1000 | 20/300 khung la tieng noi
-> nghe duoc 15.0 s tieng, bat dau xu ly
>> stt='Cậu nói lận cấn quá trời.'                          <- mic NGHE LẠI
>> tra loi [laughing] 'Tớ mới nói hay đó, cậu nghe nhầm rồi.'
```

Robot nói *"lẫn cấn"*, mic thu lại chính nó, Whisper đọc ra *"lận cấn"* — sai đúng
một dấu trên cả câu. Toàn tuyến đã được chứng minh là thông:

**TTS → loa → không khí → mic → Opus → WebSocket → VAD → Whisper → LLM → TTS**

Nên từ giờ đừng đi tìm lỗi trong đường tín hiệu nữa. Nó chạy.

---

## 2. Phần cứng đã xác nhận bằng đo đạc

| Khối | Trạng thái | Bằng chứng |
|---|---|---|
| Loa + MAX98357A | chạy | `LOA peak=25915..32767` suốt 7,5 s |
| Mic ICS-43434 | chạy | sàn im `rms≈45`, lúc có tiếng `rms 300..3400` |
| WiFi + WebSocket | chạy | `WS MO`, phiên sống 807 s liền |
| LCD, PSRAM | chạy | khởi tạo sạch trong log boot |
| Nguồn 5 V vào HDR1 | **giới hạn** | sập khi loa to — xem lỗi #2 |

### Lỗ mic bị mặt bàn bịt — đã khắc phục

U7 là mic **cửa đáy** (footprint `MIC-SMD_6P-L3.5-W2.7-P0.90-BL`), gắn ở mặt trên
board, tiếng phải chui qua **lỗ Ø0,4 mm xuyên qua tấm FR-4 dày 1,2 mm** và lỗ đó mở
ra ở **mặt dưới**. Đặt mạch nằm trên bàn là bịt kín lỗ vào duy nhất của mic.

Sau khi kê mạch lên khỏi mặt bàn, sàn nhiễu mic giảm từ `peak=1568 rms=107` xuống
`peak=170 rms=45` — giảm 9 lần đỉnh. **Luôn kê mạch lên khi test.**

---

## 3. Hai lỗi đang chặn

### Lỗi #1 — Tài khoản Fly nợ hoá đơn, server bị đóng băng

```
Error: ensure depot builder failed (status 403): Your account has overdue invoices.
https://fly.io/dashboard/mini-robo-team/billing
```

`fly deploy` và cả `fly machine update --env` đều bị chặn. Server vẫn **chạy** bình
thường (máy `683e766c149218`, image từ 09/11), nhưng **không đổi được cấu hình**.

Hệ quả cụ thể: `VAD_ENERGY = '250'` đã sửa trong [fly.toml](../ver1_man_hinh_be/server/fly.toml)
nhưng **chưa có hiệu lực** — server đang chạy vẫn dùng `1000`. Log còn in
`nguong dung 1000`.

**Vì sao phải hạ xuống 250:** ngưỡng 1000 là thước căn cho mic ver1, mà fly.toml ghi
sàn nhiễu ver1 từng là **98/504/523/762**. Sàn ver2 đo được hôm nay chỉ **12–17**,
đỉnh lúc phòng im tối đa **111**. Mic ver2 sạch hơn ver1 khoảng 20 dB nhưng vẫn bị
chấm bằng thước của ver1, nên ngưỡng nằm *trên* cả tiếng nói: loa robot kêu hết cỡ
cách mic 2 cm mà chỉ 12/300 khung vượt ngưỡng. 250 là 15 lần sàn và 2,2 lần đỉnh lúc
im — vẫn chặn nhiễu mà không chặn tiếng.

> Lưu ý: ver1 và ver2 **dùng chung một server**. Hạ ngưỡng xuống 250 sẽ ảnh hưởng cả
> ver1. Nếu sau này chạy song song hai bo thì phải tách ngưỡng theo `Device-Id`.

**Việc cần làm:** thanh toán hoá đơn Fly → `fly deploy` → kiểm tra log in
`nguong dung 250`.

### Lỗi #2 — Brownout khi loa kêu to

```
E BOD: Brownout detector was triggered
rst:0x3 (RTC_SW_SYS_RST),boot:0x8 (SPI_FAST_FLASH_BOOT)
```

Nổ **đúng lúc loa bắt đầu kêu**, ở âm lượng 60. Dòng đỉnh của MAX98357A kéo VBAT_IN
tụt xuống dưới vùng điều áp của LDO U3 (dropout 100 mV) → ESP32 sập. Cùng bản chất
với con brownout hồi chỉ cắm USB, chỉ khác nguồn gây ra là loa chứ không phải WiFi.

Cửa sổ đo được:

| Âm lượng | Hệ số `(v/100)²` | Brownout? | Năng lượng VAD | Vòng khép kín? |
|---|---|---|---|---|
| 30 | 0,09 | không | đỉnh 1884, 12/300 khung | **không** |
| 45 | 0,2025 | *chưa thử* | *chưa đo* | *chưa biết* |
| 60 | 0,36 | **có** | đỉnh 3359–5101, 20–27/300 khung | **có** |

Ở vol 60 mic còn bắt đầu xén đỉnh: `cat_dinh` lên tới 28, `peak=32767`.

**Cách chữa thật** (theo thứ tự nên làm):
1. **Cắm pin LiPo** — trở kháng cỡ milliohm, nuốt gọn dòng đỉnh. Bo vốn thiết kế để
   chạy pin; 5 V qua dây dupong vào HDR1 có trở kháng dây quá lớn.
2. Bắt thêm **tụ bulk 220–470 µF** ngay trên VBAT_IN cạnh HDR1. Bo chỉ có ~30 µF.
3. Chỉ khi hai cách trên không làm được thì mới hạ âm lượng.

---

## 4. Firmware: chip đang chạy KHÁC với mã nguồn

**Đây là cái bẫy dễ mất thời gian nhất cho phiên sau.**

| | Mã nguồn trong repo | Chip đang chạy |
|---|---|---|
| `output_volume_` | **45** | **60** |
| `CONFIG_USE_SERVER_AEC` | y | y |
| `CONFIG_ALWAYS_LISTENING` | y | y |

Lý do lệch: build hạ xuống 45 **hỏng giữa chừng vì máy hết RAM**
(`cc1plus.exe: out of memory allocating 65536 bytes`), nhưng script của tôi lúc đó
dùng `if ($?)` nên vẫn chạy bước nạp, và nạp lại đúng bản cũ vol 60 còn trong
`build/`. Script đã được sửa thành kiểm `$LASTEXITCODE`.

**Việc đầu tiên của phiên sau: build lại rồi nạp**, để chip khớp với mã nguồn.

Build phải giới hạn số luồng vì máy hết RAM. Lưu ý `idf.py -j 2 build` **sai cú
pháp** cho IDF v6 (hỏng ngay, không ra dòng biên dịch nào) — dùng `idf.py build -j 2`
hoặc `--parallel-count`.

### Hai cờ sdkconfig đã bật trong phiên này

- `CONFIG_USE_SERVER_AEC=y` — cho `kListeningModeRealtime`
  ([application.cc:1225](xiaozhi-esp32/main/application.cc#L1225)). Ở chế độ realtime,
  dòng `audio_service_.EnableVoiceProcessing(false)` trong nhánh `kDeviceStateSpeaking`
  bị **bỏ qua** ([application.cc:1085](xiaozhi-esp32/main/application.cc#L1085)), nên
  mic tiếp tục đẩy gói lên server suốt lúc loa đang nói. **Không có cờ này thì không
  có vòng khép kín.**
- `CONFIG_ALWAYS_LISTENING=y` — tự mở phiên sau khi khởi động, khỏi phải gọi "Sophia"
  bằng miệng mỗi lần reboot. Không có cờ này thì `/xiaozhi/say` trả
  `503 chua co robot nao ket noi`.

> Hai cờ này bật là để **test tự động**. Trước khi chốt sản phẩm phải cân nhắc lại:
> `ALWAYS_LISTENING` + realtime nghĩa là robot nghe liên tục và sẽ **tự nói chuyện với
> chính nó**, mỗi lượt tốn một lần gọi Whisper.

### Hai công tắc selftest vẫn đang tắt

Trong [main.cc](xiaozhi-esp32/main/main.cc): `DoLoa()` và `SelftestStart()` đều đang bị
chú thích, và [selftest_loa_tam.cc](xiaozhi-esp32/main/selftest_loa_tam.cc) để `#if 0`.
Bỏ chú thích để đo lại bằng đồng hồ. Phần in `MIC peak=` / `LOA peak=` mỗi giây thì
**vẫn chạy** — chính nó là công cụ đo chính của phiên này, chưa nên xoá.

---

## 5. Chạy lại vòng tự kiểm

Harness nằm ở [test/vong_lap.py](test/vong_lap.py). Mỗi vòng: bắn chữ lên server →
LLM + TTS → loa → mic thu lại → đẩy lên → Whisper → chấm điểm độ khớp từ.

```bash
cd ver1_man_hinh_be/server
export XZ_CTRL_TOKEN=$(grep -E '^XZ_CTRL_TOKEN=' .env | cut -d= -f2-)
export XZ_CHO=55 XZ_VONG=1
"C:/Users/minhq/.espressif/python_env/idf6.1_py3.10_env/Scripts/python.exe" \
  ../../ver2_man_hinh_to/test/vong_lap.py "Doc giup to mot cau ngan ve con meo."
```

Nó mở COM3 đọc log thiết bị song song, nên biết được loa có kêu thật không
(`LOA peak=`) và mic nghe được bao nhiêu (`MIC peak/rms`), rồi tự phát hiện brownout.

Hai điều phải nhớ khi dùng:
- **Mỗi vòng phải đổi câu khác nhau.** Dùng trùng câu thì harness bắt nhầm mốc trong
  `fly logs` và chấm điểm vào lượt của vòng trước. (Đã sửa để lấy lần xuất hiện cuối,
  nhưng chưa chạy kiểm lại lần nào.)
- Mở cổng COM **phải** đặt `dtr = False; rts = False` **trước** `open()`, không thì
  pyserial reset ESP32-S3 và cả phép đo thành vô nghĩa.

---

## 6. Việc cho phiên sau, theo thứ tự

1. **Build lại + nạp** để chip khớp mã nguồn (vol 45). Xác nhận log in `vol=45`.
   - Nếu vẫn in `vol=30` hoặc `vol=60` thì NVS đang ghi đè: `AudioCodec::Start()` đọc
     `settings.GetInt("output_volume", ...)`, giá trị lưu trong NVS thắng mặc định
     trong mã. Phải xoá vùng nvs (sẽ mất WiFi, phải cấu hình lại) hoặc gọi MCP
     `self.audio_speaker.set_volume`.
2. **Thanh toán hoá đơn Fly**, rồi `fly deploy` để `VAD_ENERGY=250` có hiệu lực.
3. Chạy `vong_lap.py` 3 vòng với 3 câu khác nhau, xác nhận không brownout và độ khớp
   từ ≥ 80%.
4. **Nói thử bằng miệng** — vòng khép kín chỉ chứng minh đường tín hiệu; nó không
   chứng minh Whisper nghe được giọng bro ở khoảng cách 30 cm. Đây mới là phép thử
   thật của sản phẩm.
5. Cắm pin LiPo rồi thử lại vol 60–100.

### Còn tồn từ trước, chưa đụng tới

- Sửa chú thích sai trong [config.h](xiaozhi-esp32/main/boards/s3-otto-lcd/config.h) và
  `pcb/ottoRobot/DOC_TRUOC.md`: vẫn ghi WROOM-1**U** và "phải cắm anten IPEX", nhưng
  bo thật gắn **WROOM-1 có anten in sẵn**.
- Xuất lại Gerber: commit `62d420c` đã dời đường 3V3 của mic (khe hở 0,10 → 0,449 mm)
  nên `gerber-ottoRobot/` và `Gerber_ottoRobot_KiCad.zip` đã cũ. Đo lại khe hở nhỏ
  nhất luôn, có thể đã khai báo được 6 mil thay vì 4 mil.
- Thân máy ver2 chưa có đế bắt vít đứng cho bo này (bốn trụ z=6,00 hiện không dùng được).
- `TTS_GAIN_DB = 12` đang đẩy luồng TTS chạm trần: `LOA peak=32767` đo trên `data[i]`
  tức **trước** khi nhân âm lượng. Đang vừa đẩy +12 dB trên server vừa cắt −21 dB dưới
  thiết bị. Nên hạ gain server và nâng âm lượng thiết bị, nhưng việc này kẹt sau lỗi #1.
- Servo: chưa đo trim, chưa xử con hông trái bị kẹt.
