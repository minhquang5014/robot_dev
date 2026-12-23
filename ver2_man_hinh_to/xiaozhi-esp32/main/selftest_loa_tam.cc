// TAM - do loa U5 -> mic U7 truoc khi app chay. Xoa khi xong bring-up.
#include <cmath>
#include <vector>
#include <driver/gpio.h>
#include <driver/i2s_std.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#define TAG "DOLOA"
static i2s_chan_handle_t tx, rx;
static volatile int hz = 0;
static volatile bool run = true, done = false;
static int out_rate; static bool stereo16;
static void Feeder(void*) {
    static int16_t b16[480]; static int32_t b32[240]; float ph = 0, a = 0; size_t w;
    while (run) {
        int f = hz;
        for (int i = 0; i < 240; i++) {
            a += ((f ? 10362.0f : 0.0f) - a) * 0.002f;
            ph += 2 * (float)M_PI * (f ? f : 1000) / out_rate; if (ph > 2 * (float)M_PI) ph -= 2 * (float)M_PI;
            float s = a * sinf(ph); b16[2 * i] = b16[2 * i + 1] = (int16_t)s; b32[i] = (int32_t)s << 16;
        }
        if (stereo16) i2s_channel_write(tx, b16, sizeof(b16), &w, portMAX_DELAY);
        else i2s_channel_write(tx, b32, sizeof(b32), &w, portMAX_DELAY);
    }
    done = true; vTaskDelete(nullptr);
}
static float LockIn(int f) {   // bien do tai tan so f trong ~1 s, don vi nhu log MIC
    static int32_t b[256]; size_t r; double re = 0, im = 0; int n = 0; const int N = 16000;
    for (int i = 0; i < 20; i++) i2s_channel_read(rx, b, sizeof(b), &r, 200);
    while (n < N) {
        if (i2s_channel_read(rx, b, sizeof(b), &r, 200) != ESP_OK) return -1;
        for (size_t i = 0; i < r / 4 && n < N; i++, n++) {
            double w = 1 - cos(2 * M_PI * n / N), p = 2 * M_PI * fmod((double)f * n / 16000, 1.0), v = (b[i] >> 13) * w;
            re += v * cos(p); im += v * sin(p);
        }
    }
    return 2 * sqrt(re * re + im * im) / N;
}
static void Pins(const char* t) {
    for (gpio_num_t g : {GPIO_NUM_7, GPIO_NUM_15, GPIO_NUM_16}) {
        gpio_input_enable(g); int hi = 0, e = 0, l = gpio_get_level(g);
        for (int i = 0; i < 20000; i++) { int v = gpio_get_level(g); hi += v; e += v != l; l = v; }
        ESP_LOGI(TAG, "%s IO%d: cao %d%%, doi muc %d lan", t, g, hi / 200, e);
    }
}
void DoLoa() {
    adc_oneshot_unit_handle_t u; adc_oneshot_unit_init_cfg_t uc = {}; uc.unit_id = ADC_UNIT_2;
    adc_oneshot_chan_cfg_t cc = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    adc_cali_handle_t cal; adc_cali_curve_fitting_config_t kc = {}; kc.unit_id = ADC_UNIT_2; kc.atten = ADC_ATTEN_DB_12; kc.bitwidth = ADC_BITWIDTH_12;
    adc_oneshot_new_unit(&uc, &u); adc_oneshot_config_channel(u, ADC_CHANNEL_3, &cc);
    bool ok = adc_cali_create_scheme_curve_fitting(&kc, &cal) == ESP_OK;
    auto vbat = [&]() { int s = 0, raw = 0, mv = 0; for (int i = 0; i < 16; i++) { adc_oneshot_read(u, ADC_CHANNEL_3, &raw); if (ok) adc_cali_raw_to_voltage(cal, raw, &mv); s += mv; } return s / 8; };
    ESP_LOGI(TAG, "VBAT=%d mV", vbat());
    i2s_chan_config_t c1 = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER); i2s_new_channel(&c1, nullptr, &rx);
    i2s_std_config_t m = {.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000), .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO), .gpio_cfg = {}};
    m.gpio_cfg.mclk = GPIO_NUM_NC; m.gpio_cfg.bclk = GPIO_NUM_5; m.gpio_cfg.ws = GPIO_NUM_4; m.gpio_cfg.dout = GPIO_NUM_NC; m.gpio_cfg.din = GPIO_NUM_6;
    m.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT; i2s_channel_init_std_mode(rx, &m); i2s_channel_enable(rx);
    for (int k = 0; k < 2; k++) {
        stereo16 = k == 0; out_rate = stereo16 ? 16000 : 24000; const char* t = stereo16 ? "[16bit stereo]" : "[32bit mono]";
        i2s_chan_config_t c0 = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER); i2s_new_channel(&c0, &tx, nullptr);
        i2s_std_config_t s = m; s.clk_cfg.sample_rate_hz = out_rate;
        if (stereo16) s.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
        s.gpio_cfg.bclk = GPIO_NUM_15; s.gpio_cfg.ws = GPIO_NUM_16; s.gpio_cfg.dout = GPIO_NUM_7; s.gpio_cfg.din = GPIO_NUM_NC;
        i2s_channel_init_std_mode(tx, &s); i2s_channel_enable(tx);
        run = true; done = false; xTaskCreate(Feeder, "feeder", 4096, nullptr, 10, nullptr);
        for (int f : {1000, 2200, 3100}) {
            hz = 0; vTaskDelay(pdMS_TO_TICKS(150)); float a = LockIn(f);
            hz = f; vTaskDelay(pdMS_TO_TICKS(150)); float b = LockIn(f);
            if (f == 1000) { Pins(t); ESP_LOGI(TAG, "VBAT khi keu=%d mV", vbat()); }
            ESP_LOGI(TAG, "%s %d Hz: im=%.1f keu=%.1f", t, f, a, b);
        }
#if 0   // TAM: 1 = keu 300 Hz mai mai de do bang dong ho, 0 = chay tiep vao app
        if (stereo16) {
            ESP_LOGI(TAG, "PHAT LIEN TUC 1000 Hz, -10 dBFS");
            for (;;) {
                hz = 0; vTaskDelay(pdMS_TO_TICKS(150)); float a = LockIn(1000);
                hz = 1000; float s = 0; for (int i = 0; i < 15; i++) { vTaskDelay(pdMS_TO_TICKS(50)); s = LockIn(1000); ESP_LOGI(TAG, "LT 1000 Hz: im=%.1f keu=%.1f VBAT=%d", a, s, vbat()); }
            }
        }
#endif
        hz = 0; run = false; while (!done) vTaskDelay(1);
        i2s_channel_disable(tx); i2s_del_channel(tx);
    }
    i2s_channel_disable(rx); i2s_del_channel(rx); if (ok) adc_cali_delete_scheme_curve_fitting(cal); adc_oneshot_del_unit(u);
    ESP_LOGI(TAG, "XONG DOLOA");
}
