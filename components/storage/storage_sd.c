#include "storage.h"
#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include "esp_err.h"
#include "esp_log.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"
#include "driver/sdmmc_host.h"

static const char* TAG = "SD Storage";

void init_storage_sd()
{
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();

    gpio_set_pull_mode(15, GPIO_PULLUP_ONLY);   // CMD, needed in 4- and 1- line modes
    gpio_set_pull_mode(2, GPIO_PULLUP_ONLY);    // D0, needed in 4- and 1-line modes
    gpio_set_pull_mode(4, GPIO_PULLUP_ONLY);    // D1, needed in 4-line mode only
    gpio_set_pull_mode(12, GPIO_PULLUP_ONLY);   // D2, needed in 4-line mode only
    gpio_set_pull_mode(13, GPIO_PULLUP_ONLY);   // D3, needed in 4- and 1-line modes


    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = true,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };
    sdmmc_card_t* card;
    esp_err_t ret = esp_vfs_fat_sdmmc_mount(SD_MOUND_POINT, &host, &slot_config, &mount_config, &card);

    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount filesystem. "
                "If you want the card to be formatted, set format_if_mount_failed = true.");
        }
        else {
            ESP_LOGE(TAG, "Failed to initialize the card (%s). "
                "Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret));
        }
        return;
    }
    ESP_LOGI(TAG, "Filesystem mounted");

    // Card has been initialized, print its properties
    sdmmc_card_print_info(stdout, card);

    // 输出 SD 卡总容量和剩余空间
    size_t total_bytes = card->csd.capacity * 512LL;
    // size_t avail_bytes = total_bytes - (card->csd.capacity - card->status.free_blocks) * 512LL;

    ESP_LOGI(TAG, "SD card total size: %u bytes\n", total_bytes);
    // ESP_LOGI(TAG, "SD card available size: %d bytes\n", avail_bytes);

}

FILE* open_file(char* file_name)
{
    char file_path[80] = { 0 };
    snprintf(file_path, sizeof(file_path), "%s/%s", SD_MOUND_POINT, file_name);
    FILE* f = fopen(file_path, "wb");
    if (f == NULL)ESP_LOGE(TAG, "Open %s file Fail.", file_path);
    return f;
}

int save_file(char* buf, size_t len, FILE* file)
{
    // char file_path[60];
    // snprintf(file_path, sizeof(file_path), "%s/%s", SD_MOUND_POINT, file_name);
    // FILE* f = fopen(file_path, "wb");
    if (file == NULL) {
        ESP_LOGW(TAG, "Failed to writing file.");
        return -1;
    }
    return fwrite(buf, sizeof(char), len, file);
    // fclose(f);
    // return 0;
}

int close_file(FILE* file)
{
    if (file == NULL)return -1;
    return fclose(file);
}