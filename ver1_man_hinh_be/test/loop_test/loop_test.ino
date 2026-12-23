/*
  THU VONG KIN loa -> mic tren ESP32-S3 (ver1). May tinh gui mot cau noi xuong,
  board PHAT ra loa va DONG THOI THU bang mic, roi gui tieng mic ve may tinh de
  dua cho Whisper. Whisper chep dung cau -> ca loa, amp, mic deu on.

      Loa  MAX98357A: DIN GPIO7, BCLK GPIO15, LRC GPIO16   (I2S0, phat)
      Mic  INMP441  : SCK GPIO5, WS GPIO4,   SD GPIO6      (I2S1, thu)
      Mach sac FM5324GA: chan K -> GPIO2 (open-drain). Amp lay 5V tu mach FM nen
      board nhan K ngay luc khoi dong va moi 15 s de tang ap khong tat.

  Giao thuc Serial (USB goc, CDCOnBoot=cdc):
      may tinh gui:  'P'  (phat cau noi nhung san trong clip.h)
      board tra ve:  "RECSTART" + PCM mic 16-bit mono 16 kHz (dai hon 0.6 s) + "RECEND"
      'k' = nhan K ngay

  Xong thi nap lai firmware robot (idf.py flash).
*/
#include <Arduino.h>
#include <driver/i2s.h>
#include "clip.h"

#define SPK_DIN   7
#define SPK_BCLK  15
#define SPK_LRC   16
#define MIC_SCK   5
#define MIC_WS    4
#define MIC_SD    6
#define PIN_K     2
#define SR        16000
#define TAIL_MS   600      // thu them sau khi phat xong (vang, tre)

unsigned long lastK = 0;

void pressK() {
  digitalWrite(PIN_K, LOW);
  pinMode(PIN_K, OUTPUT_OPEN_DRAIN);   // chi keo xuong GND, khong day 3.3V vao K
  digitalWrite(PIN_K, LOW);
  delay(200);
  pinMode(PIN_K, INPUT);               // tha noi = nha
}

void setupI2S() {
  i2s_config_t tx = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = SR,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8, .dma_buf_len = 256, .use_apll = false,
    .tx_desc_auto_clear = true,
  };
  i2s_pin_config_t tp = {.mck_io_num = I2S_PIN_NO_CHANGE, .bck_io_num = SPK_BCLK,
                         .ws_io_num = SPK_LRC, .data_out_num = SPK_DIN,
                         .data_in_num = I2S_PIN_NO_CHANGE};
  i2s_driver_install(I2S_NUM_0, &tx, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &tp);

  i2s_config_t rx = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SR,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,   // L/R noi GND -> kenh trai (do 05/11)
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8, .dma_buf_len = 256, .use_apll = false,
  };
  i2s_pin_config_t rp = {.mck_io_num = I2S_PIN_NO_CHANGE, .bck_io_num = MIC_SCK,
                         .ws_io_num = MIC_WS, .data_out_num = I2S_PIN_NO_CHANGE,
                         .data_in_num = MIC_SD};
  i2s_driver_install(I2S_NUM_1, &rx, 0, NULL);
  i2s_set_pin(I2S_NUM_1, &rp);
}

bool readExact(uint8_t* dst, size_t n, unsigned long timeoutMs) {
  size_t got = 0;
  unsigned long t = millis();
  while (got < n && millis() - t < timeoutMs) {
    int a = Serial.available();
    if (a > 0) got += Serial.readBytes(dst + got, min((size_t)a, n - got));
  }
  return got == n;
}

void playAndRecord() {
  // Cau noi nhung san trong flash (clip.h): gui 200 KB qua cong USB goc cua S3 bi
  // rot byte (do 05/11), con chieu board -> may tinh thi khong sao.
  const int16_t* play = CLIP;
  int nPlay = CLIP_LEN;
  int nRec = nPlay + SR * TAIL_MS / 1000;
  int16_t* rec = (int16_t*)ps_malloc(nRec * 2);
  if (!rec) {
    Serial.printf("ERR khong xin duoc PSRAM (con %u byte)\n", ESP.getFreePsram());
    return;
  }

  i2s_zero_dma_buffer(I2S_NUM_0);
  int32_t raw[256];
  int16_t st[256 * 2];
  int pi = 0, ri = 0;
  size_t w, br;
  // Phat va thu xen ke tung khung 256 mau: hai dong ho I2S cung 16 kHz nen khop nhip.
  while (ri < nRec) {
    int m = 0;
    for (; m < 256; m++) {
      int16_t s = pi < nPlay ? play[pi++] : 0;
      st[2 * m] = s; st[2 * m + 1] = s;
    }
    i2s_write(I2S_NUM_0, st, sizeof(st), &w, portMAX_DELAY);
    i2s_read(I2S_NUM_1, raw, sizeof(raw), &br, portMAX_DELAY);
    int k = br / 4;
    for (int i = 0; i < k && ri < nRec; i++) rec[ri++] = (int16_t)(raw[i] >> 16);
  }

  Serial.print("RECSTART");
  Serial.write((uint8_t*)rec, nRec * 2);
  Serial.print("RECEND");
  Serial.flush();
  free(rec);
}

void setup() {
  pinMode(PIN_K, INPUT);
  pressK();                 // bat tang ap ngay cho amp co 5V
  lastK = millis();
  Serial.setRxBufferSize(16384);   // mac dinh vai tram byte -> rot byte khi may tinh gui 200 KB
  Serial.begin(921600);
  delay(300);
  setupI2S();
  Serial.printf("READY loop_test, PSRAM trong %u byte\n", ESP.getFreePsram());
}

void loop() {
  if (millis() - lastK > 15000) { lastK = millis(); pressK(); }
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == 'P') playAndRecord();
  if (c == 'k') { pressK(); lastK = millis(); Serial.println("OK K"); }
}
