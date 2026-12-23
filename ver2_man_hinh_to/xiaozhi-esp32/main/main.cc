#include <esp_log.h>
#include <esp_err.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "application.h"

#define TAG "main"

void DoLoa();  // TAM: selftest_loa_tam.cc
void SelftestStart();  // TAM: selftest_tam.cc

extern "C" void app_main(void)
{
    // Initialize NVS flash for WiFi configuration
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing NVS flash to fix corruption");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize and run the application
    // DoLoa();  // TAM - tat de khong keu tone 17 giay luc boot. Bo // de do lai.
    auto& app = Application::GetInstance();
    app.Initialize();
    // SelftestStart();  // TAM - tat de loa khong tu goi Sophia chen vao hoi thoai.
    app.Run();  // This function runs the main event loop and never returns
}
