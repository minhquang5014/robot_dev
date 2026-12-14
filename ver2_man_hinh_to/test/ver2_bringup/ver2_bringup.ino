/*
  BRING-UP MACH VER2 (ottoRobot V1.1-k2) — test tung khoi mot sau khi mount.

  Doc "../BRINGUP.md" TRUOC. Giai doan 0..2 (soi mat, do nguoi, do dong) phai
  dat roi moi nap file nay. Script chi lam giai doan 4 — test chuc nang.

  Chan lay tu Netlist_ottoRobotV1.1_2026-11-05.tel, khong phai doan:

      LCD S1 (ST7789 240x240, KHONG co chan CS)
          SCL  IO9    SDA  IO10   DC  IO46   RST  IO11   BL  IO3 (cong AO3400A)
      Mic U7 (ICS-43434, L/R noi GND => kenh TRAI)   I2S1
          WS   IO4    SCK  IO5    SD  IO6
      Amp U5 (MAX98357A, SD_MODE keo len 1M => LUON BAT)   I2S0
          DIN  IO7    BCLK IO15   LRCLK IO16
      Servo
          SERVO1 IO17 HDR1.6   SERVO2 IO18 HDR1.5
          SERVO3 IO39 HDR3.5   SERVO4 IO38 HDR3.6
          SERVO5 IO8  HDR4.6   SERVO6 IO12 HDR4.5
      Khac
          BAT_DET IO14 (chia 100k/100k, ADC2)   CHG_DET IO21   BOOT IO0

  Nap (PSRAM=opi bat buoc vi la ban N16R8):
      arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi .
      arduino-cli upload  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi -p <CONG> .

  Mo Serial 115200, go 'h' ra menu. KHONG tu chay gi — bro go lenh nao chay cai do,
  de con nhin dong tren nguon ban.

  CANH BAO: cam servo TUNG CON MOT. Sau con SG90 khoi dong cung luc keo dinh ~2,5A.
*/
#include <Arduino.h>
#include <SPI.h>
#include <driver/i2s.h>
#include <math.h>

// ---------------- chan ----------------
#define LCD_SCL   9
#define LCD_SDA   10
#define LCD_DC    46
#define LCD_RST   11
#define LCD_BL    3

#define MIC_WS    4
#define MIC_SCK   5
#define MIC_SD    6

#define SPK_DIN   7
#define SPK_BCLK  15
#define SPK_LRC   16

#define BAT_DET   14
#define CHG_DET   21
#define BTN_BOOT  0

static const int SERVO_PIN[6] = { 17, 18, 39, 38, 8, 12 };
static const char* SERVO_HDR[6] = { "HDR1.6", "HDR1.5", "HDR3.5", "HDR3.6", "HDR4.6", "HDR4.5" };

// ---------------- quet chan: bang ky vong ----------------
// Doc 2 lan: 1 lan bat keo-len noi, 1 lan bat keo-xuong noi (~45k).
// Chan tha noi  -> 1,0      Tro ngoai 10k len 3V3 -> 1,1     10k xuong GND -> 0,0
// Nen: 0,0 o chan khong phai IO3 = CHAP XUONG GND
//      1,1 o chan khong phai IO0 = CHAP LEN 3V3
struct ChanKyVong { uint8_t pin; const char* ten; int8_t up; int8_t dn; };
static const ChanKyVong QUET[] = {
  { LCD_SCL, "LCD_SCL  IO9 ",  1, 0 },
  { LCD_SDA, "LCD_SDA  IO10",  1, 0 },
  { LCD_DC,  "LCD_DC   IO46",  1, 0 },   // chan strapping, so do co the le
  { LCD_RST, "LCD_RST  IO11",  1, 0 },
  { LCD_BL,  "LCD_BL   IO3 ",  0, 0 },   // R12 10k xuong GND
  { MIC_WS,  "441_WS   IO4 ",  1, 0 },
  { MIC_SCK, "441_SCK  IO5 ",  1, 0 },
  { MIC_SD,  "441_SD   IO6 ",  1, 0 },   // R10 1M xuong GND, noi tro 45k thang
  { SPK_DIN, "357_DIN  IO7 ",  1, 0 },
  { SPK_BCLK,"357_BCLK IO15",  1, 0 },
  { SPK_LRC, "357_LRCLK IO16", 1, 0 },
  { 17,      "SERVO1   IO17",  1, 0 },
  { 18,      "SERVO2   IO18",  1, 0 },
  { 39,      "SERVO3   IO39",  1, 0 },
  { 38,      "SERVO4   IO38",  1, 0 },
  { 8,       "SERVO5   IO8 ",  1, 0 },
  { 12,      "SERVO6   IO12",  1, 0 },
  { CHG_DET, "CHG_DET  IO21", -1, -1 },  // tuy TP4054 / cap USB
  { BAT_DET, "BAT_DET  IO14", -1, -1 },  // tuy ap pin, khong ket luan duoc
  { BTN_BOOT,"IO0 (BOOT)   ",  1, 1 },   // R7 10k len 3V3
};
static const int SO_QUET = sizeof(QUET) / sizeof(QUET[0]);

// ---------------- LCD: driver ST7789 toi gian ----------------
// Panel khong noi MISO va khong co CS => chi ghi duoc, khong doc nguoc.
// Man sang dung mau = dat. Man den = tu do 4 duong SPI bang dong ho.
SPIClass lcdSPI(FSPI);
static const uint32_t LCD_HZ = 40000000;
static bool lcd_da_init = false;

static void lcdCmd(uint8_t c) {
  digitalWrite(LCD_DC, LOW);
  lcdSPI.transfer(c);
}
static void lcdDat(uint8_t d) {
  digitalWrite(LCD_DC, HIGH);
  lcdSPI.transfer(d);
}
static void lcdCmdDat(uint8_t c, const uint8_t* d, size_t n) {
  lcdCmd(c);
  for (size_t i = 0; i < n; i++) lcdDat(d[i]);
}

static void lcdInit() {
  pinMode(LCD_DC, OUTPUT);
  pinMode(LCD_RST, OUTPUT);
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, LOW);

  lcdSPI.begin(LCD_SCL, -1, LCD_SDA, -1);   // sck, miso, mosi, ss
  lcdSPI.beginTransaction(SPISettings(LCD_HZ, MSBFIRST, SPI_MODE0));

  digitalWrite(LCD_RST, HIGH); delay(10);
  digitalWrite(LCD_RST, LOW);  delay(10);
  digitalWrite(LCD_RST, HIGH); delay(150);

  lcdCmd(0x01); delay(150);                 // SWRESET
  lcdCmd(0x11); delay(150);                 // SLPOUT
  { uint8_t d = 0x55; lcdCmdDat(0x3A, &d, 1); } delay(10);   // COLMOD 16bit
  { uint8_t d = 0x00; lcdCmdDat(0x36, &d, 1); }              // MADCTL
  lcdCmd(0x21); delay(10);                  // INVON - panel 240x240 can dao mau
  lcdCmd(0x13); delay(10);                  // NORON
  lcdCmd(0x29); delay(150);                 // DISPON

  lcdSPI.endTransaction();
  lcd_da_init = true;
}

static void lcdWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  uint8_t c[4];
  c[0] = x0 >> 8; c[1] = x0 & 0xFF; c[2] = x1 >> 8; c[3] = x1 & 0xFF;
  lcdCmdDat(0x2A, c, 4);
  c[0] = y0 >> 8; c[1] = y0 & 0xFF; c[2] = y1 >> 8; c[3] = y1 & 0xFF;
  lcdCmdDat(0x2B, c, 4);
  lcdCmd(0x2C);
  digitalWrite(LCD_DC, HIGH);
}

static void lcdFill(uint16_t mau) {
  static uint16_t hang[240];
  for (int i = 0; i < 240; i++) hang[i] = (mau >> 8) | (mau << 8);   // doi endian
  lcdSPI.beginTransaction(SPISettings(LCD_HZ, MSBFIRST, SPI_MODE0));
  lcdWindow(0, 0, 239, 239);
  for (int y = 0; y < 240; y++) lcdSPI.writeBytes((uint8_t*)hang, sizeof(hang));
  lcdSPI.endTransaction();
}

// ---------------- PWM servo: bao API cho ca core 2.x va 3.x ----------------
static bool pwmGan(uint8_t pin, uint8_t kenh) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)kenh;
  return ledcAttach(pin, 50, 16);
#else
  ledcSetup(kenh, 50, 16);
  ledcAttachPin(pin, kenh);
  return true;
#endif
}
static void pwmGhi(uint8_t pin, uint8_t kenh, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)kenh;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(kenh, duty);
#endif
}
static void pwmNha(uint8_t pin, uint8_t kenh) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)kenh;
  ledcDetach(pin);
#else
  (void)kenh;
  ledcDetachPin(pin);
#endif
}
// chu ky 20ms = 65536 don vi => 1 us = 3,2768 don vi
static uint32_t usToDuty(uint32_t us) { return (uint32_t)((uint64_t)us * 65536ULL / 20000ULL); }

// ================= cac bai test =================

static void testChip() {
  Serial.println(F("\n--- i: chip / bo nho ---"));
  Serial.printf("  chip      : %s, %d nhan, rev %d\n",
                ESP.getChipModel(), ESP.getChipCores(), ESP.getChipRevision());
  Serial.printf("  flash     : %u MB\n",
                (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)));
  size_t ps = ESP.getPsramSize();
  Serial.printf("  PSRAM     : %u MB  %s\n", (unsigned)(ps / (1024 * 1024)),
                ps >= 8 * 1024 * 1024 ? "DAT" : "LOI");
  if (ps < 8 * 1024 * 1024) {
    Serial.println(F("  !! N16R8 phai thay 8 MB PSRAM."));
    Serial.println(F("     0 MB = chua bat PSRAM=opi luc nap, HOAC module hàn loi."));
  }
  if (ESP.getFlashChipSize() < 16 * 1024 * 1024)
    Serial.println(F("  !! Flash phai 16 MB. It hon = sai FlashSize luc nap hoac sai module."));
  // doc MAC tu efuse — khong can bat WiFi (bat WiFi se chiem ADC2 cua BAT_DET)
  uint64_t mac = ESP.getEfuseMac();
  Serial.printf("  MAC efuse : %04X%08X\n",
                (unsigned)(uint16_t)(mac >> 32), (unsigned)(uint32_t)mac);
  Serial.println(F("  (U2 la ban 1U — phai cam anten IPEX thi WiFi moi an)"));
}

static void testQuetChan() {
  Serial.println(F("\n--- p: quet muc logic tat ca chan (tim chap thiec) ---"));
  Serial.println(F("  chan            keo-len keo-xuong  ket qua"));
  int loi = 0, bo_qua = 0;
  for (int i = 0; i < SO_QUET; i++) {
    const ChanKyVong& k = QUET[i];
    pinMode(k.pin, INPUT_PULLUP);   delayMicroseconds(500);
    int up = digitalRead(k.pin);
    pinMode(k.pin, INPUT_PULLDOWN); delayMicroseconds(500);
    int dn = digitalRead(k.pin);
    pinMode(k.pin, INPUT);

    const char* kq;
    if (k.up < 0) { kq = "(khong ket luan)"; bo_qua++; }
    else if (up == k.up && dn == k.dn) kq = "dat";
    else if (up == 0 && dn == 0) { kq = "** CHAP XUONG GND **"; loi++; }
    else if (up == 1 && dn == 1) { kq = "** CHAP LEN 3V3 **";   loi++; }
    else { kq = "** LECH KY VONG **"; loi++; }

    Serial.printf("  %-15s   %d       %d      %s\n", k.ten, up, dn, kq);
  }
  Serial.printf("  => %d chan nghi van, %d chan khong ket luan duoc\n", loi, bo_qua);
  if (loi == 0) Serial.println(F("  Khong thay chap. Luu y: bai nay KHONG phat hien duoc mach HO."));
  else          Serial.println(F("  Co nghi van — soi lai mối hàn cac chan tren roi do dong ho."));
}

static void testPin() {
  Serial.println(F("\n--- b: dien ap pin (BAT_DET IO14, chia 100k/100k) ---"));
  Serial.println(F("  Luu y: IO14 nam tren ADC2, dung chung khoi voi WiFi."));
  Serial.println(F("  Script nay chua bat WiFi nen doc duoc; firmware chinh phai nho."));
  analogSetPinAttenuation(BAT_DET, ADC_11db);
  uint32_t tong = 0;
  for (int i = 0; i < 16; i++) { tong += analogReadMilliVolts(BAT_DET); delay(5); }
  uint32_t mv = tong / 16;
  float vbat = mv * 2.0f / 1000.0f;      // chia doi nen nhan 2
  Serial.printf("  ADC doc   : %u mV\n", (unsigned)mv);
  Serial.printf("  => VBAT    : %.2f V\n", vbat);
  if (vbat < 2.5f)
    Serial.println(F("  !! Qua thap — chua cam pin, hoac R1/R2 ho, hoac duong BAT_DET dut."));
  else if (vbat > 4.4f)
    Serial.println(F("  !! Qua cao — sai gia tri R1/R2, hoac BAT_DET cham vao net khac."));
  else if (vbat < 3.3f)
    Serial.println(F("  Pin gan can. Sac truoc khi test servo."));
  else
    Serial.println(F("  Trong dai hop ly cho 1 cell LiPo."));
}

static void testSac() {
  Serial.println(F("\n--- c: CHG_DET (IO21, tu TP4054) ---"));
  pinMode(CHG_DET, INPUT);
  int n = 0;
  for (int i = 0; i < 20; i++) { n += digitalRead(CHG_DET); delay(10); }
  Serial.printf("  muc doc   : %d/20 lan HIGH\n", n);
  Serial.println(F("  TP4054 keo chan STAT xuong khi dang sac."));
  Serial.println(F("  Thu: rut USB -> doc lai -> cam USB -> doc lai, phai thay DOI."));
  Serial.println(F("  Khong doi + LED1 khong sang = TP4054 hoac LED1 co van de."));
}

static void testNut() {
  Serial.println(F("\n--- k: nut BOOT (SW2 tren IO0) ---"));
  pinMode(BTN_BOOT, INPUT_PULLUP);
  Serial.println(F("  Nhan giu nut BOOT trong 5 giay toi..."));
  bool thay = false;
  uint32_t t0 = millis();
  while (millis() - t0 < 5000) {
    if (digitalRead(BTN_BOOT) == LOW) { thay = true; break; }
    delay(10);
  }
  if (thay) {
    Serial.println(F("  DAT — bat duoc luc nhan."));
    while (digitalRead(BTN_BOOT) == LOW) delay(10);
  } else {
    Serial.println(F("  Khong bat duoc. Hoac bro khong nhan, hoac SW2 ho / IO0 dut."));
  }
}

static void testDenNen() {
  Serial.println(F("\n--- l: den nen LCD (IO3 -> cong AO3400A) ---"));
  pinMode(LCD_BL, OUTPUT);
  Serial.println(F("  Nhap nhay 6 lan, nhin man hinh:"));
  for (int i = 0; i < 6; i++) {
    digitalWrite(LCD_BL, HIGH); Serial.println(F("    SANG")); delay(400);
    digitalWrite(LCD_BL, LOW);  Serial.println(F("    TAT "));  delay(400);
  }
  digitalWrite(LCD_BL, HIGH);
  Serial.println(F("  Giu SANG. Khong thay gi => kiem U6 (AO3400A), R9 (10R), duong IO3."));
}

static void testManHinh() {
  Serial.println(F("\n--- d: man hinh LCD (ST7789 qua SPI) ---"));
  if (!lcd_da_init) { Serial.println(F("  khoi tao...")); lcdInit(); }
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
  struct { uint16_t m; const char* t; } mau[] = {
    { 0xF800, "DO" }, { 0x07E0, "XANH LA" }, { 0x001F, "XANH DUONG" },
    { 0xFFFF, "TRANG" }, { 0x0000, "DEN" },
  };
  for (auto& x : mau) {
    Serial.printf("    to %s\n", x.t);
    lcdFill(x.m);
    delay(700);
  }
  lcdFill(0x07E0);
  Serial.println(F("  Giu mau XANH LA."));
  Serial.println(F("  Man den thui  => SPI khong toi: do IO9/IO10/IO46/IO11."));
  Serial.println(F("  Sai mau       => bo dong lenh INVON (0x21) trong lcdInit()."));
  Serial.println(F("  Lech vi tri   => panel co offset, chinh lcdWindow()."));
  Serial.println(F("  LUU Y: panel khong noi MISO va khong co CS nen khong doc nguoc duoc —"));
  Serial.println(F("         bai nay phai nhin bang mat, script khong tu ket luan duoc."));
}

static void testLoa() {
  Serial.println(F("\n--- s: loa (MAX98357A qua I2S0) ---"));
  Serial.println(F("  Cam loa vao CN2 truoc khi chay."));
  const int SR = 16000;
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  c.sample_rate = SR;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  c.dma_buf_count = 8;
  c.dma_buf_len = 256;
  c.use_apll = false;
  c.tx_desc_auto_clear = true;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = SPK_BCLK;
  p.ws_io_num = SPK_LRC;
  p.data_out_num = SPK_DIN;
  p.data_in_num = I2S_PIN_NO_CHANGE;

  if (i2s_driver_install(I2S_NUM_0, &c, 0, NULL) != ESP_OK) {
    Serial.println(F("  !! i2s_driver_install loi"));
    return;
  }
  i2s_set_pin(I2S_NUM_0, &p);

  const int N = 256;
  static int16_t buf[N * 2];
  float pha = 0.0f;
  struct { int hz; float bien; const char* t; } b[] = {
    { 1000, 0.25f, "1 kHz nho  (25%)" },
    { 1000, 0.90f, "1 kHz to   (90%)" },
    {  440, 0.60f, "440 Hz     (60%)" },
  };
  for (auto& x : b) {
    Serial.printf("    phat %s\n", x.t);
    float buoc = 2.0f * PI * x.hz / SR;
    uint32_t t0 = millis();
    while (millis() - t0 < 800) {
      for (int i = 0; i < N; i++) {
        int16_t v = (int16_t)(sinf(pha) * 32000.0f * x.bien);
        pha += buoc; if (pha > 2 * PI) pha -= 2 * PI;
        buf[i * 2] = v; buf[i * 2 + 1] = v;
      }
      size_t w; i2s_write(I2S_NUM_0, buf, sizeof(buf), &w, portMAX_DELAY);
    }
    delay(250);
  }
  i2s_driver_uninstall(I2S_NUM_0);
  Serial.println(F("  Khong nghe gi => kiem U5, L1/L2, CN2, va 3 duong IO7/IO15/IO16."));
  Serial.println(F("  Re/vo tieng   => nguon VBAT_IN yeu hoac loa qua tai."));
  Serial.println(F("  Nho: SD_MODE keo len 1M nen amp LUON bat, tieng bup luc boot la binh thuong."));
}

static void testMic() {
  Serial.println(F("\n--- m: mic (ICS-43434 qua I2S1) ---"));
  const int SR = 16000;
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = SR;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;      // L/R noi GND => kenh trai
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  c.dma_buf_count = 8;
  c.dma_buf_len = 256;
  c.use_apll = false;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = MIC_SCK;
  p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE;
  p.data_in_num = MIC_SD;

  if (i2s_driver_install(I2S_NUM_1, &c, 0, NULL) != ESP_OK) {
    Serial.println(F("  !! i2s_driver_install loi"));
    return;
  }
  i2s_set_pin(I2S_NUM_1, &p);
  i2s_zero_dma_buffer(I2S_NUM_1);
  delay(100);

  Serial.println(F("  Noi to vao mic trong 8 giay, vach phai dai ra:"));
  const int N = 256;
  static int32_t buf[N];
  uint32_t t0 = millis();
  int32_t dinh_chung = 0;
  bool bien_dong = false;
  int32_t mau_dau = 0; bool co_mau_dau = false;

  while (millis() - t0 < 8000) {
    size_t r = 0;
    if (i2s_read(I2S_NUM_1, buf, sizeof(buf), &r, pdMS_TO_TICKS(200)) != ESP_OK) continue;
    int n = r / sizeof(int32_t);
    if (n <= 0) continue;
    int32_t dinh = 0;
    for (int i = 0; i < n; i++) {
      int32_t v = buf[i] >> 8;                // 24 bit nam o MSB cua khe 32 bit
      if (!co_mau_dau) { mau_dau = v; co_mau_dau = true; }
      if (v != mau_dau) bien_dong = true;
      int32_t a = v < 0 ? -v : v;
      if (a > dinh) dinh = a;
    }
    if (dinh > dinh_chung) dinh_chung = dinh;
    int vach = (int)(dinh / 40000);
    if (vach > 50) vach = 50;
    Serial.print(F("    |"));
    for (int i = 0; i < vach; i++) Serial.print('#');
    Serial.println();
    delay(120);
  }
  i2s_driver_uninstall(I2S_NUM_1);

  Serial.printf("  dinh cao nhat: %ld\n", (long)dinh_chung);
  if (!bien_dong)
    Serial.println(F("  !! Mau KHONG DOI — duong SD (IO6) dut/ket, hoac U7 chua an thiec."));
  else if (dinh_chung < 5000)
    Serial.println(F("  !! Co bien dong nhung qua nho — kiem U7 va duong IO4/IO5."));
  else
    Serial.println(F("  DAT — mic co tin hieu."));
}

static void testServo(int idx) {
  if (idx < 0 || idx > 5) return;
  int pin = SERVO_PIN[idx];
  Serial.printf("\n--- %d: SERVO%d (IO%d, %s) ---\n", idx + 1, idx + 1, pin, SERVO_HDR[idx]);
  Serial.println(F("  CAM TUNG CON MOT. Nguon phai chiu duoc >=1A cho mot con SG90."));
  Serial.println(F("  Doi chieu nhan in lua tren bo (DUI/CHAN, TRAI/PHAI, MO RONG)"));
  Serial.println(F("  de biet con nay dieu khien khop nao."));

  uint8_t kenh = idx;
  if (!pwmGan(pin, kenh)) { Serial.println(F("  !! gan PWM loi")); return; }

  // lac nhe quanh giua: 1500 -> 1300 -> 1500 -> 1700 -> 1500 us
  const uint32_t moc[] = { 1500, 1300, 1500, 1700, 1500 };
  for (uint32_t us : moc) {
    Serial.printf("    xung %lu us\n", (unsigned long)us);
    pwmGhi(pin, kenh, usToDuty(us));
    delay(600);
  }
  pwmNha(pin, kenh);
  Serial.println(F("  Khong nhuc nhich => do thong mach chan module -> pad header,"));
  Serial.println(F("  va kiem VBAT_IN tai pad 3/4 cua header do."));
  Serial.println(F("  Giat roi dung => nguon sut ap, dong khong du."));
}

static void testKhongDong() {
  Serial.println(F("\n=== a: chay lien tuc cac bai KHONG dong (bo servo) ==="));
  testChip();
  testQuetChan();
  testPin();
  testSac();
  testDenNen();
  testManHinh();
  testLoa();
  testMic();
  Serial.println(F("\n=== xong. Servo phai go tay 1..6, tung con mot. ==="));
}

static void menu() {
  Serial.println(F("\n================ BRING-UP OTTO VER2 ================"));
  Serial.println(F("  i  chip / PSRAM / flash"));
  Serial.println(F("  p  quet muc logic moi chan  <-- bai tim chap, chay sau 'i'"));
  Serial.println(F("  b  dien ap pin (BAT_DET)"));
  Serial.println(F("  c  CHG_DET / sac"));
  Serial.println(F("  k  nut BOOT"));
  Serial.println(F("  l  den nen LCD"));
  Serial.println(F("  d  man hinh LCD to mau"));
  Serial.println(F("  s  loa bip        (cam loa vao CN2 truoc)"));
  Serial.println(F("  m  mic do muc am"));
  Serial.println(F(" 1-6 servo 1..6     (CAM TUNG CON MOT)"));
  Serial.println(F("  a  chay het cac bai khong dong"));
  Serial.println(F("  h  menu nay"));
  Serial.println(F("===================================================="));
  Serial.print(F("> "));
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);
  delay(300);

  // de moi chan ngoai vi o che do an toan, chua dong gi
  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, LOW);

  Serial.println(F("\n\n*** mach ver2 (ottoRobot V1.1-k2) — bring-up ***"));
  Serial.println(F("Doc ../BRINGUP.md truoc. Do nguoi va do dong phai dat roi moi chay day."));
  Serial.println(F("Khong tu chay gi — go lenh de chay tung bai."));
  menu();
}

void loop() {
  if (!Serial.available()) { delay(20); return; }
  int ch = Serial.read();
  while (Serial.available()) Serial.read();      // bo phan con lai cua dong
  if (ch == '\r' || ch == '\n') return;

  switch (ch) {
    case 'i': testChip();      break;
    case 'p': testQuetChan();  break;
    case 'b': testPin();       break;
    case 'c': testSac();       break;
    case 'k': testNut();       break;
    case 'l': testDenNen();    break;
    case 'd': testManHinh();   break;
    case 's': testLoa();       break;
    case 'm': testMic();       break;
    case 'a': testKhongDong(); break;
    case '1': case '2': case '3':
    case '4': case '5': case '6': testServo(ch - '1'); break;
    case 'h': menu(); return;
    default:
      Serial.printf("khong hieu '%c', go 'h' ra menu\n", (char)ch);
      break;
  }
  Serial.print(F("\n> "));
}
