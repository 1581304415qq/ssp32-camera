#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_camera.h"
#include "storage.h"
#include "station.h"
#include "camera.h"
#include "cache.h"
#include "http_server.h"
#include "time_sync.h"

// 8MB PSRAM
// 4MB FLASH

static const char* TAG = "Camera";

void app_main(void)
{
    printf("Hello camera!\n");
    vTaskDelay(5000 / portTICK_PERIOD_MS);

    /* Print chip information */
    esp_chip_info_t chip_info;
    uint32_t flash_size;
    esp_chip_info(&chip_info);
    printf("This is %s chip with %d CPU core(s), %s%s%s%s, ",
        CONFIG_IDF_TARGET,
        chip_info.cores,
        (chip_info.features & CHIP_FEATURE_WIFI_BGN) ? "WiFi/" : "",
        (chip_info.features & CHIP_FEATURE_BT) ? "BT" : "",
        (chip_info.features & CHIP_FEATURE_BLE) ? "BLE" : "",
        (chip_info.features & CHIP_FEATURE_IEEE802154) ? ", 802.15.4 (Zigbee/Thread)" : "");

    unsigned major_rev = chip_info.revision / 100;
    unsigned minor_rev = chip_info.revision % 100;
    printf("silicon revision v%d.%d, ", major_rev, minor_rev);
    if (esp_flash_get_size(NULL, &flash_size) != ESP_OK) {
        printf("Get flash size failed");
        return;
    }

    printf("%" PRIu32 "MB %s flash\n", flash_size / (uint32_t)(1024 * 1024),
        (chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "embedded" : "external");

    flash_size = esp_psram_get_size();

    printf("%" PRIu32 "MB %s psram\n", flash_size / (uint32_t)(1024 * 1024),
        (chip_info.features & CHIP_FEATURE_EMB_PSRAM) ? "embedded" : "external");

    printf("Minimum free heap size: %" PRIu32 " bytes\n", esp_get_minimum_free_heap_size());

    cache_init();
    storage_init();

    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    wifi_init_sta();
    wifi_start_sta();
    while (!wifi_test()) {
        ESP_LOGI(TAG, "Wait for wifi connection.....");
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }

    update_time_from_nvs();

    if (camera_init() != 0) {
        ESP_LOGE(TAG, "camera initilize error.");
    }

    vTaskDelay(1000 / portTICK_PERIOD_MS);

    // if (camera_start() != 0) {
    //     ESP_LOGE(TAG, "camera start error.");
    // }

    // Http server
    http_read_file_hook(readFile);
    http_init(HTML_BASE_PATH);
    start_http_server();

    while (1) {
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        // save_file("xxxxx", 6, "test.txt");
    }
    printf("Restarting now.\n");
    fflush(stdout);
    esp_restart();
}
