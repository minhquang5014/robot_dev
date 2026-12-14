#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// VER2 — bo mach custom "ottoRobot V1.1-k2" (xem ../../../../pcb/ottoRobot/).
// ESP32-S3-WROOM-1U-N16R8 + man mau ST7789 240x240 (SPI) + Otto 2 chan.
//
// So do chan duoi day lay tu netlist that cua bo:
//   pcb/Netlist_ottoRobotV1.1_2026-11-05.tel
// Doi chan o day thi phai doi ca ver2_man_hinh_to/test/ver2_bringup/.
//
// U2 la ban 1U — KHONG co anten in san, phai cam anten IPEX thi WiFi moi chay.
//
// Khac ver1 o cho man hinh: ver1 dung OLED don sac 128x64 qua I2C (2 day),
// ver2 dung man mau 240x240 qua SPI de chay bo 21 bieu cam GIF cua
// otto-emoji-gif-component — bo do ve san cho dung 240x240.
//
// Chan khong dung duoc tren S3, nhac lai de khoi cham vao:
//   GPIO22..25 khong ton tai | 26..32 SPI flash | 33..37 PSRAM octal (ban R8)
//   19/20 USB D-/D+ | 43/44 UART0
// Bo nay CO dung 2 chan strapping, deu an toan vi muc luc boot da duoc chot:
//   IO3  (den nen LCD) — R12 10k xuong GND giu muc thap luc boot
//   IO46 (LCD_DC)      — co keo xuong noi, chi bi ghi sau khi boot xong
// Chan con trong tren bo: IO1, IO2, IO13, IO40, IO41, IO42, IO47, IO48.

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

#define AUDIO_I2S_METHOD_SIMPLEX

#ifdef AUDIO_I2S_METHOD_SIMPLEX

// Mic U7 = ICS-43434 (KHONG phai INMP441). Chan L/R noi GND => kenh TRAI.
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6

// Amp U5 = MAX98357A. SD_MODE keo len VBAT_IN qua R11 (1M) => LUON BAT,
// khong co GPIO nao tat duoc. Tieng "bup" luc boot la binh thuong.
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_16

#else

#define AUDIO_I2S_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_5
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_6
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_7

#endif

// ---- Nut ----
// Bo chi co DUY NHAT mot nut: SW2 tren IO0 (in lua "BOOT").
// Hai nut kia cua ver1 khong ton tai tren bo nay:
//   IO47 khong noi di dau | IO38 gio la SERVO4, cam dung lam nut
// De GPIO_NUM_NC — Button::Button() tu thoat som nen khong chiem chan nao,
// va moi OnClick/OnPressDown tren chung tu dong thanh vo hieu.
// Chuc nang goi wake word da chuyen sang GIU LAU nut BOOT, xem
// s3_otto_lcd_board.cc.
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define TOUCH_BUTTON_GPIO       GPIO_NUM_NC
#define ASR_BUTTON_GPIO         GPIO_NUM_NC

// ---- Man mau ST7789 240x240 qua SPI (S1, FPC 12 chan o mat B.Cu) ----
// Panel KHONG co chan CS va khong noi MISO, nen:
//   - DISPLAY_CS_PIN de NC (CS noi chet ben trong panel)
//   - khong doc nguoc duoc gi tu panel, loi chi phat hien bang mat
#define DISPLAY_SPI_HOST        SPI3_HOST
#define DISPLAY_CLK_PIN         GPIO_NUM_9    // LCD_SCL  -> S1 pad 9
#define DISPLAY_MOSI_PIN        GPIO_NUM_10   // LCD_SDA  -> S1 pad 10
#define DISPLAY_DC_PIN          GPIO_NUM_46   // LCD_DC   -> S1 pad 7
#define DISPLAY_RST_PIN         GPIO_NUM_11   // LCD_RST  -> S1 pad 11
#define DISPLAY_BACKLIGHT_PIN   GPIO_NUM_3    // LCD_BL   -> cong MOSFET U6 (AO3400A)
#define DISPLAY_CS_PIN          GPIO_NUM_NC

#define LCD_TYPE_ST7789_SERIAL
#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY  false
// Man IPS ST7789 thuong phai dao mau, khong dao thi hinh ra am ban.
#define DISPLAY_INVERT_COLOR true
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_RGB
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0
// U6 la MOSFET kenh N noi thap: muc CAO tren IO3 = den nen SANG, khong dao.
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false
#define DISPLAY_SPI_MODE 3

// ---- Servo ----
// Ba header 2x3, moi cai: pad 1-2 = GND, pad 3-4 = VBAT_IN, pad 5-6 = tin hieu.
//
//   HDR1 (in lua DUI/CHAN) : pad 6 = IO17   pad 5 = IO18
//   HDR3 (in lua DUI/CHAN) : pad 5 = IO39   pad 6 = IO38
//   HDR4 (in lua TRAI/PHAI, MO RONG) : pad 6 = IO8   pad 5 = IO12
//
// HDR1 va HDR3 la hai chan (moi cai mot dui + mot ban chan), HDR4 de hai tay.
// HDR3 xoay 180 do nen so pad cua hang tren bi lat nguoc so voi HDR1 — vi vay
// dui cua HDR1 nam o pad 6 con dui cua HDR3 nam o pad 5.
//
// CHUA CHAC: ben nao la TRAI ben nao la PHAI. Nhan in lua chi la hinh ve cua
// board, khong gan voi footprint, nen khong suy ra duoc tu file. Lap that ma
// thay robot buoc nguoc thi DOI CHO hai dong LEFT/RIGHT duoi day — khong can
// thao day. Dung lenh 1..6 trong test/ver2_bringup de biet con nao la con nao.
#define OTTO_LEFT_LEG_GPIO   GPIO_NUM_17   // HDR1 pad 6 (dui)
#define OTTO_LEFT_FOOT_GPIO  GPIO_NUM_18   // HDR1 pad 5 (ban chan)
#define OTTO_RIGHT_LEG_GPIO  GPIO_NUM_39   // HDR3 pad 5 (dui)
#define OTTO_RIGHT_FOOT_GPIO GPIO_NUM_38   // HDR3 pad 6 (ban chan)

// Hai kenh tay tren HDR4 — bo co san, firmware chua dung toi.
#define OTTO_LEFT_ARM_GPIO   GPIO_NUM_8    // HDR4 pad 6
#define OTTO_RIGHT_ARM_GPIO  GPIO_NUM_12   // HDR4 pad 5

// ---- Do pin va trang thai sac ----
// BAT_DET di qua cau chia 100k/100k (R1/R2) nen dien ap that = so doc x 2.
// CANH BAO: IO14 thuoc ADC2, dung chung khoi voi WiFi. Doc ADC2 trong luc
// WiFi dang bat se loi hoac ra rac — phai doc khi WiFi tat, hoac bo qua.
#define BAT_DETECT_GPIO      GPIO_NUM_14
#define BAT_DETECT_RATIO     2.0f
// CHG_DET noi chan STAT cua TP4054 (U8), keo xuong thap khi dang sac.
#define CHARGE_DETECT_GPIO   GPIO_NUM_21

#endif // _BOARD_CONFIG_H_
