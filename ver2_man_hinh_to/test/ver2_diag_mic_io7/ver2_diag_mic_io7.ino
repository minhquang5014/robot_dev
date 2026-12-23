/*
  CHAN DOAN ver2: mic U7 (ICS-43434) + chan IO7 (357_DIN).

  - I2S1 chay LIEN TUC (SCK IO5, WS IO4, SD IO6) de cam dong ho do duoc:
      U7 chan 4 (SCK) va chan 1 (WS) phai thay ~1,6 V (xung 50%, dong ho DC lay trung binh).
      U7 chan 5 (VDD) = 3,3 V.  U7 chan 6 (SD): mic song thi KHAC 0 V.
  - Doc ca 2 khe trai/phai: neu chan L/R (U7.2) khong an thiec, mic co the
    day du lieu sang khe PHAI thay vi TRAI.
  - Do ap tuong tu tren IO7 (ADC1_CH6) khi tha noi va khi bat keo-xuong noi:
      ~3,1 V ca hai lan  -> chap cung vao nguon (3V3 hoac VBAT_IN)
      ~1-2,5 V           -> bi mot thu yeu keo len (vd U5 lap xoay, chan OUTP)
      ~0 V khi keo-xuong -> chi la chan tha noi, khong loi

  Nap:
    arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi .
    arduino-cli upload  --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi -p <CONG> .
*/
#include <Arduino.h>
#include <driver/i2s.h>
#include <driver/gpio.h>

#define MIC_WS  4
#define MIC_SCK 5
#define MIC_SD  6
#define SPK_DIN 7

static int docIO7(bool keoXuong) {
  if (keoXuong) gpio_pulldown_en((gpio_num_t)SPK_DIN);
  else          gpio_pulldown_dis((gpio_num_t)SPK_DIN);
  gpio_pullup_dis((gpio_num_t)SPK_DIN);
  delay(5);
  long tong = 0;
  for (int i = 0; i < 32; i++) tong += analogReadMilliVolts(SPK_DIN);
  return (int)(tong / 32);
}

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  analogReadResolution(12);
  analogSetPinAttenuation(SPK_DIN, ADC_11db);
  analogReadMilliVolts(SPK_DIN);          // gan chan vao ADC truoc

  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = 16000;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;   // lay ca 2 khe
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  c.dma_buf_count = 8;
  c.dma_buf_len = 256;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = MIC_SCK;
  p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE;
  p.data_in_num = MIC_SD;
  if (i2s_driver_install(I2S_NUM_1, &c, 0, NULL) != ESP_OK) Serial.println("!! i2s install loi");
  i2s_set_pin(I2S_NUM_1, &p);
  // Keo-len noi (~45k) manh hon R10 1M: mic KHONG day SD -> doc toan bit 1 (-1).
  // Mic CO day SD xuong 0 -> van doc 0. Phan biet "mic chet/khong nguon" voi "mic xuat 0".
  gpio_pullup_en((gpio_num_t)MIC_SD);
  Serial.println("\n=== CHAN DOAN mic U7 + IO7 — I2S dang chay lien tuc, cam dong ho do duoc ===");
}

void loop() {
  static int32_t buf[512];
  size_t r = 0;
  i2s_read(I2S_NUM_1, buf, sizeof(buf), &r, pdMS_TO_TICKS(200));
  int n = r / sizeof(int32_t);

  int32_t mn[2] = {INT32_MAX, INT32_MAX}, mx[2] = {INT32_MIN, INT32_MIN};
  int khac0[2] = {0, 0};
  for (int i = 0; i < n; i++) {
    int k = i & 1;                         // 0 = khe dau, 1 = khe sau
    int32_t v = buf[i] >> 8;
    if (v < mn[k]) mn[k] = v;
    if (v > mx[k]) mx[k] = v;
    if (buf[i] != 0) khac0[k]++;
  }

  static uint32_t tIn = 0;
  if (millis() - tIn > 1000) {
    tIn = millis();
    Serial.printf("MIC khe0: min %8ld max %8ld khac0 %3d/%d | khe1: min %8ld max %8ld khac0 %3d/%d",
                  (long)mn[0], (long)mx[0], khac0[0], n / 2,
                  (long)mn[1], (long)mx[1], khac0[1], n / 2);
    int thaNoi = docIO7(false);
    int keoXuong = docIO7(true);
    gpio_pulldown_dis((gpio_num_t)SPK_DIN);
    Serial.printf("  || IO7: tha noi %4d mV, keo-xuong %4d mV\n", thaNoi, keoXuong);
  }
}
