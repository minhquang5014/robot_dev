# Quy trình bật nguồn lần đầu — mạch ver2 (ottoRobot V1.1-k2)

Làm **đúng thứ tự**. Mỗi giai đoạn chỉ sang bước sau khi bước trước đạt.
Nguyên tắc: tìm chập trước khi cấp nguồn, đo dòng trước khi chạy chức năng.

Mọi số chân dưới đây lấy từ `pcb/Netlist_ottoRobotV1.1_2026-11-05.tel` và
`pcb/BOM_ottoRobotV1.1_ottoRobotV1.1_2026-11-05.xlsx`, không phải phỏng đoán.

## Linh kiện trên mạch

| Ref | Mã | Việc |
|---|---|---|
| U2 | ESP32-S3-**WROOM-1U**-N16R8 | MCU — **bản 1U, phải cắm anten IPEX** |
| U3 | HE9073A33M5R | LDO 3,3V (VBAT_IN → VCC_3V3) |
| U5 | MAX98357A | Amp class-D I2S cho loa |
| U6 | AO3400A | MOSFET N đóng cắt đèn nền LCD |
| U7 | ICS-43434 | Mic MEMS I2S (**không phải INMP441**) |
| U8 | TP4054 | IC sạc Li-ion, R6 = 2kΩ đặt dòng sạc |
| S1 | LCD 240×240 1.54" ST7789 | **không có chân CS** |
| SW1 | XKB5858-Z-E | Công tắc nguồn (VBAT → VBAT_IN) |
| SW2 | TS35CA | Nút BOOT (IO0) |
| U9 / CN1 | PH2.0 2P / 1.25 2P | Hai cổng pin, **cùng net VBAT** |
| CN2 | 1.25 2P | Cổng loa (VO+ / VO−) |

### Hai điều phải biết trước khi cắm điện

1. **USB-C không nuôi mạch.** `VUSB` chỉ đi tới TP4054. Hệ thống ăn từ `VBAT`
   qua SW1. Không lắp pin thì TP4054 sẽ tự đẩy áp lên VBAT và mạch *có thể*
   chạy, nhưng chập chờn khi tải nặng. **Bring-up phải có pin hoặc nguồn bàn
   cấp vào VBAT.**
2. **Không có nút reset.** EN chỉ có R3 (10k) + C6 (1µF) — reset lúc bật nguồn.
   Muốn vào chế độ nạp thủ công: giữ BOOT rồi gạt SW1 tắt–bật. Bình thường
   không cần, vì ESP32-S3 nạp qua USB-CDC tự vào được.

## Giai đoạn 0 — nhìn bằng mắt (chưa cấp nguồn)

Soi kính lúp, đừng bỏ qua, đây là chỗ bắt được nhiều lỗi nhất:

- [ ] U2, U5, U7 có chân nào thừa thiếc nối sang chân bên cạnh không
- [ ] Pad tản nhiệt dưới U2 và U5 đã ăn thiếc chưa (kề nghiêng mạch nhìn khe)
- [ ] U3, U6, U8 đúng chiều (chấm chân 1 / vát góc)
- [ ] LED1 đúng chiều cực
- [ ] C/R có con nào bị hút lệch dựng đứng (tombstone) không
- [ ] Chân USB-C và chân LCD có bị hở mối nào không
- [ ] **Chưa cắm pin, chưa cắm loa, chưa cắm servo**

## Giai đoạn 1 — đo nguội (vẫn chưa cấp nguồn)

Đồng hồ để thang **điện trở**. Tụ sẽ nạp nên số nhảy lên dần rồi đứng — đọc số
**sau khi đứng yên**.

### 1a. Chập nguồn — quan trọng nhất

Điểm đo: `VBAT` = U9 chân 1 · `GND` = U9 chân 2 · `VBAT_IN` = HDR1 pad 3
`VCC_3V3` = S1 pad 3 · `VUSB` = C7 pad 1

| Đo giữa | Phải ra | Nếu ~0 Ω |
|---|---|---|
| VBAT ↔ GND | không được 0 Ω | chập pin — **dừng, tìm chập** |
| VBAT_IN ↔ GND | không được 0 Ω | chập nguồn servo |
| VCC_3V3 ↔ GND | không được 0 Ω | chập 3V3 |
| VUSB ↔ GND | không được 0 Ω | chập USB |
| VCC_3V3 ↔ VBAT_IN | không được 0 Ω | LDO U3 chập vào–ra |

Tôi không ghi con số kỳ vọng chính xác vì nó phụ thuộc mạch nội trong module và
thang đo từng đồng hồ. Ngưỡng cần nhớ chỉ một cái: **0 Ω (hoặc vài Ω) là chập**.
Vài chục kΩ trở lên là bình thường.

### 1b. Công tắc nguồn SW1

| Đo | Vị trí SW1 | Phải ra |
|---|---|---|
| VBAT ↔ VBAT_IN | BẬT | < 1 Ω |
| VBAT ↔ VBAT_IN | TẮT | hở |

Không đổi theo vị trí công tắc → SW1 hàn lỗi hoặc chết.

### 1c. Điện trở — kiểm trở có đúng giá trị và đã ăn thiếc

| Đo giữa | Phải ra | Trở |
|---|---|---|
| U2.22 (BAT_DET) ↔ GND | 100 kΩ | R2 |
| U2.22 (BAT_DET) ↔ VBAT | 100 kΩ | R1 |
| U2.3 (EN) ↔ VCC_3V3 | 10 kΩ | R3 |
| U2.27 (IO0) ↔ VCC_3V3 | 10 kΩ | R7 |
| U2.15 (LCD_BL) ↔ GND | 10 kΩ | R12 |
| USB1.A5 (CC1) ↔ GND | 5,1 kΩ | R5 |
| USB1.B5 (CC2) ↔ GND | 5,1 kΩ | R4 |

Thiếu R4/R5 thì củ sạc USB-C sẽ không cấp điện — lỗi hay gặp.

### 1d. Thông mạch GND và nguồn servo

Thang **còi** (continuity), phải kêu:

- [ ] HDR1 pad 1 ↔ pad 2 ↔ HDR3 pad 1,2 ↔ HDR4 pad 1,2 ↔ GND
- [ ] HDR1 pad 3 ↔ pad 4 ↔ HDR3 pad 3,4 ↔ HDR4 pad 3,4 ↔ VBAT_IN
- [ ] U9 chân 1 ↔ CN1 chân 1 (cùng net VBAT)
- [ ] U2 chân 1, chân 40 ↔ GND

### 1e. Thông mạch tín hiệu — **đây là bài test "hở" bro cần**

Đo từ chân module sang chân ngoại vi. Kêu còi = mối hàn ăn. **Không kêu = hở**,
đúng cái cần tìm. Cột GPIO là số chân dùng trong firmware.

| Net | U2 chân | Đến | GPIO |
|---|---|---|---|
| LCD_SCL | 17 | S1 pad 9 | **9** |
| LCD_SDA | 18 | S1 pad 10 | **10** |
| LCD_DC | 16 | S1 pad 7 | **46** |
| LCD_RST | 19 | S1 pad 11 | **11** |
| LCD_BL | 15 | U6 chân 1 (cổng) | **3** |
| 441_WS | 4 | U7 chân 1 | **4** |
| 441_SCK | 5 | U7 chân 4 | **5** |
| 441_SD | 6 | U7 chân 6 | **6** |
| 357_DIN | 7 | U5 chân 1 | **7** |
| 357_BCLK | 8 | U5 chân 16 | **15** |
| 357_LRCLK | 9 | U5 chân 14 | **16** |
| SERVO1 | 10 | HDR1 pad 6 | **17** |
| SERVO2 | 11 | HDR1 pad 5 | **18** |
| SERVO3 | 32 | HDR3 pad 5 | **39** |
| SERVO4 | 31 | HDR3 pad 6 | **38** |
| SERVO5 | 12 | HDR4 pad 6 | **8** |
| SERVO6 | 20 | HDR4 pad 5 | **12** |
| BAT_DET | 22 | R1/R2 | **14** |
| CHG_DET | 23 | U8 chân 1 | **21** |
| IO0 | 27 | SW2 chân 1 | **0** |
| USB_DM | 13 | USB1 A7/B7 | 19 |
| USB_DP | 14 | USB1 A6/B6 | 20 |

Còn lại không nối đi đâu: IO1, IO2, IO13, IO40, IO41, IO42, IO43, IO44, IO47,
IO48. IO33–37 bị PSRAM của bản N16R8 chiếm.

## Giai đoạn 2 — cấp nguồn, đo dòng (chưa nạp firmware)

**Cách an toàn nhất: nguồn bàn có giới hạn dòng.**

1. Đặt **3,8 V**, giới hạn dòng **150 mA**.
2. Nối vào U9 (chân 1 = +, chân 2 = −). Chưa cắm loa, servo, anten.
3. Gạt SW1 **BẬT**.

| Dòng đo được | Kết luận |
|---|---|
| Chạm giới hạn 150 mA, áp sụt | **Chập — tắt ngay**, quay lại 1a |
| ~20–50 mA | Bình thường, module đang chạy ROM |
| ~0 mA | Hở — SW1, LDO U3, hoặc mối nguồn chưa ăn |

Dải 20–50 mA là **ước lượng** từ dòng nghỉ của ESP32-S3 cộng MAX98357A (luôn
bật, xem dưới) và ICS-43434; chưa đo thực tế trên bo này. Điều chắc chắn là
chạm giới hạn 150 mA thì có chập.

4. Đo `VCC_3V3` tại S1 pad 3 → phải **3,3 V ± 0,1**. Sai → LDO U3 hỏng/lắp sai.

Không có nguồn bàn thì dùng pin qua đồng hồ để thang **A** nối tiếp cực dương,
nhưng mất tác dụng bảo vệ khi chập — soi kỹ giai đoạn 1a trước.

### MAX98357A luôn bật

SD_MODE (U5 chân 4) kéo lên VBAT_IN qua R11 = 1 MΩ, **không có GPIO nào tắt được
amp**. Hệ quả: loa sẽ *bụp* lúc bật nguồn, và amp ăn dòng nghỉ liên tục. Đây là
thiết kế của bản gốc, không phải lỗi hàn.

## Giai đoạn 3 — nạp firmware test

Cắm **anten IPEX** vào U2 trước (bo là bản 1U). Giữ pin/nguồn nối vào VBAT,
SW1 bật, rồi cắm USB-C.

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi \
  ver2_man_hinh_to/test/ver2_bringup
arduino-cli upload  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi \
  -p <CONG> ver2_man_hinh_to/test/ver2_bringup
```

`PSRAM=opi` bắt buộc — bản N16R8 dùng PSRAM octal.

Không thấy cổng COM → giữ BOOT, gạt SW1 tắt rồi bật, thả BOOT.

## Giai đoạn 4 — test chức năng

Mở Serial 115200, gõ `h` ra menu. Chạy theo thứ tự rủi ro tăng dần:

| Lệnh | Test | Tìm ra lỗi gì |
|---|---|---|
| `i` | Chip, PSRAM, flash | Module hàn lỗi, PSRAM không ăn |
| `p` | Quét mức logic mọi chân | **Chập thiếc sang GND / 3V3** |
| `b` | Đọc ADC pin | R1/R2 hoặc đường BAT_DET hở |
| `c` | Đọc CHG_DET | TP4054 / LED sạc |
| `k` | Nút BOOT | SW2 |
| `l` | Đèn nền LCD | U6, R9, R12, đường IO3 |
| `d` | Màn hình tô màu | 4 đường SPI tới LCD |
| `s` | Loa bíp | MAX98357A, L1/L2, CN2 |
| `m` | Mic đo mức âm | ICS-43434 |
| `1`–`6` | Từng servo lắc nhẹ | Từng đường SERVO + header |

**Lệnh `p` là bài tự động tìm chập**, chạy ngay sau `i`.

Cắm loa và servo **chỉ khi tới bài của nó**, và servo thì **cắm từng con một** —
sáu con SG90 khởi động cùng lúc kéo đỉnh khoảng 2,5 A, nguồn bàn 150 mA sẽ sập.
Tới bài servo thì nâng giới hạn dòng lên 2–3 A hoặc chuyển sang pin thật.

## Những thứ script không kiểm được

Nói trước để bro không tin nhầm:

- **LCD không đọc ngược được.** Panel không nối MISO và không có chân CS, nên
  firmware chỉ ghi ra chứ không hỏi lại được. Màn sáng và đúng màu = đạt; màn
  đen thì phải tự tay dò 4 đường SPI.
- **Amp không đọc ngược được.** MAX98357A không có đường phản hồi. Nghe thấy
  tiếng = đạt.
- **Mạch hở ở net chỉ có một đầu** (IO1, IO40, IO41…) thì không test được vì
  chúng vốn không nối đi đâu.
- **BAT_DET nằm trên ADC2** (GPIO14). ADC2 dùng chung khối với WiFi, nên phải
  đọc pin **khi WiFi đang tắt**. Script test đọc lúc chưa bật WiFi nên không
  sao, nhưng firmware chính phải nhớ điều này.
