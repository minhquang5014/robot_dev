// TAM - bai tu test bring-up ver2: loa robot tu goi "Sophia" + hoi, mic robot tu nghe.
// Xoa tep nay, dong goi trong main.cc/CMakeLists.txt va 2 tep selftest_*.ogg khi xong.
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <mbedtls/base64.h>
#include <atomic>
#include <cstdio>
#include "application.h"
#include "board.h"
#include "assets/lang_config.h"
#define TAG "SELFTEST"
static int16_t* rec = nullptr;
static constexpr int kMax = 16000 * 14;
static std::atomic<int> pos{0};
static std::atomic<bool> on{false};
void SelftestFeed(const int16_t* d, int n) {
    if (!on || rec == nullptr) return;
    int p = pos;
    for (int i = 0; i < n && p < kMax; i++) rec[p++] = d[i];
    pos = p;
}
static bool WaitState(DeviceState s, bool equal, int ms) {
    for (int t = 0; t < ms; t += 20) {
        if ((Application::GetInstance().GetDeviceState() == s) == equal) return true;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return false;
}
static void Dump(int cycle) {
    on = false;
    int n = pos;
    printf("@REC %d %d\n", cycle, n);
    static unsigned char out[700];
    for (int i = 0; i < n; i += 240) {
        size_t len = 0;
        int k = n - i < 240 ? n - i : 240;
        mbedtls_base64_encode(out, sizeof(out), &len, (unsigned char*)(rec + i), k * 2);
        printf("@P %.*s\n", (int)len, out);
        if (i % 4800 == 0) vTaskDelay(1);
    }
    printf("@END\n");
}
static void Task(void*) {
    auto& app = Application::GetInstance();
    auto& audio = app.GetAudioService();
    rec = (int16_t*)heap_caps_malloc(kMax * 2, MALLOC_CAP_SPIRAM);
    WaitState(kDeviceStateIdle, true, 120000);
    vTaskDelay(pdMS_TO_TICKS(6000));
    auto codec = Board::GetInstance().GetAudioCodec();
    ESP_LOGI(TAG, "am luong hien tai %d", codec->output_volume());
    // Do loa->mic: 11 = im lang (doi chung), 12 = muc hien tai
    for (int k = 11; k <= 12; k++) {
        pos = 0; on = true;
        if (k == 12) audio.PlaySound(Lang::Sounds::OGG_SELFTEST_TONE);
        vTaskDelay(pdMS_TO_TICKS(4000));
        Dump(k);
    }
    ESP_LOGI(TAG, "XONG TONE");
    for (int c = 1; c <= 1; c++) {
        pos = 0; on = true;
        ESP_LOGI(TAG, "== luot %d: loa goi Sophia", c);
        audio.PlaySound(Lang::Sounds::OGG_SELFTEST_WAKE);
        if (!WaitState(kDeviceStateIdle, false, 5000)) {
            ESP_LOGW(TAG, "luot %d: KHONG DANH THUC", c);
            Dump(c); continue;
        }
        if (!WaitState(kDeviceStateListening, true, 15000)) { ESP_LOGW(TAG, "luot %d: KHONG VAO LISTENING", c); continue; }
        vTaskDelay(pdMS_TO_TICKS(700));
        pos = 0; on = true;
        ESP_LOGI(TAG, "luot %d: loa hoi", c);
        audio.PlaySound(Lang::Sounds::OGG_SELFTEST_ASK);
        bool ok = WaitState(kDeviceStateListening, false, 20000);
        on = false;
        ESP_LOGI(TAG, "luot %d: %s", c, ok ? "server da chot cau" : "SERVER KHONG CHOT");
        int64_t t0 = esp_log_timestamp();
        WaitState(kDeviceStateIdle, true, 40000);
        ESP_LOGI(TAG, "luot %d: noi trong %d ms", c, (int)(esp_log_timestamp() - t0));
        Dump(c);
        vTaskDelay(pdMS_TO_TICKS(4000));
    }
    ESP_LOGI(TAG, "XONG SELFTEST");
    vTaskDelete(nullptr);
}
void SelftestStart() { xTaskCreate(Task, "selftest", 6144, nullptr, 2, nullptr); }
