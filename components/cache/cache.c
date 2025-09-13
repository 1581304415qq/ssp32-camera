#include "cache.h"
#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "hash_map.h"
#include "esp_partition.h"
#include <assert.h>
#include "util.h"

static const uint32_t CACHE_AREA[] = { 0, 256 * 1024 };
static const char* TAG = "Cache";
static bool isStart = false;
#define TASK_STACK_SIZE 1024*3

bool cache_test(void)
{
    return isStart;
}

// 分区内存映射
#define PARTITION_LABEL "cache"
static esp_partition_t* partition = NULL;
esp_partition_mmap_handle_t map_handle;
const void* map_ptr;

// spiffs文件系统
static HashTable* cache;
#define TABLE_SIZE 5

static esp_vfs_spiffs_conf_t conf = {
.base_path = HTML_BASE_PATH,
.partition_label = "html",
.max_files = 10,
.format_if_mount_failed = true
};

static void cache_init_th(void* param)
{
    ESP_LOGI(TAG, "Initializing SPIFFS");

    // Use settings defined above to initialize and mount SPIFFS filesystem.
    // Note: esp_vfs_spiffs_register is an all-in-one convenience function.
    esp_err_t ret = esp_vfs_spiffs_register(&conf);

    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount or format filesystem");
        }
        else if (ret == ESP_ERR_NOT_FOUND) {
            ESP_LOGE(TAG, "Failed to find SPIFFS partition");
        }
        else {
            ESP_LOGE(TAG, "Failed to initialize SPIFFS (%s)", esp_err_to_name(ret));
        }
        goto end;
    }

    // ESP_LOGI(TAG, "Performing SPIFFS_check().");
    // ret = esp_spiffs_check(conf.partition_label);
    // if (ret != ESP_OK) {
    //     ESP_LOGE(TAG, "SPIFFS_check() failed (%s)", esp_err_to_name(ret));
    //     goto end;
    // }
    // else {
    //     ESP_LOGI(TAG, "SPIFFS_check() successful");
    // }

    size_t total = 0, used = 0;
    ret = esp_spiffs_info(conf.partition_label, &total, &used);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get SPIFFS partition information (%s). Formatting...", esp_err_to_name(ret));
        esp_spiffs_format(conf.partition_label);
        goto end;
    }
    else {
        ESP_LOGI(TAG, "Partition size: total: %d, used: %d", total, used);
    }

    // Check consistency of reported partition size info.
    if (used > total) {
        ESP_LOGW(TAG, "Number of used bytes cannot be larger than total. Performing SPIFFS_check().");
        ret = esp_spiffs_check(conf.partition_label);
        // Could be also used to mend broken files, to clean unreferenced pages, etc.
        // More info at https://github.com/pellepl/spiffs/wiki/FAQ#powerlosses-contd-when-should-i-run-spiffs_check
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "SPIFFS_check() failed (%s)", esp_err_to_name(ret));
            goto end;
        }
        else {
            ESP_LOGI(TAG, "SPIFFS_check() successful");
        }
    }
    isStart = true;

    // Cache缓存
    // Find the partition map in the partition table
    partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, PARTITION_LABEL);
    assert(partition != NULL);
    // erase flash
    // ESP_ERROR_CHECK(esp_partition_erase_range(partition, 0, partition->size));

end:
    vTaskDelete(NULL);
}

void cache_init(void)
{
    cache = create_table(TABLE_SIZE);

    if (xTaskCreate(cache_init_th, "cache_init_th", TASK_STACK_SIZE, NULL, 10, NULL) == pdPASS) {
    }
    else {
        ESP_LOGE(TAG, "Cache initilize error.");
    }
}

void cache_deinit()
{
    destroy_table(cache);
    // All done, unmount partition and disable SPIFFS
    esp_vfs_spiffs_unregister(conf.partition_label);
    ESP_LOGI(TAG, "SPIFFS unmounted");
    partition = NULL;
    isStart = false;
}

static long getFileSize(const char* filename) {
    struct stat st;
    if (stat(filename, &st) == -1) {
        return -1;  // 获取文件信息失败
    }
    return st.st_size;
}

/**
 *@brief 文件读取
 *
 * @param filename 文件名
 * @param offset   读取位置
 * @param str      存储位置
 * @param str_size 存储大小
 * @return uint32_t 读取长度
 */
static int32_t _readFile(const char* filename, uint32_t offset, char* str, uint32_t str_size)
{
    long fsize = getFileSize(filename);
    if (fsize < 0) {
        printf("%s文件不存在\n", filename);
        return -1;
    }
    ESP_LOGI(TAG, "读取文件大小:%lu\n", fsize);
    if ((fsize - offset) > str_size) {
        printf("缓存太小不小于%lu\n", fsize - offset);
        return 0;
    }

    FILE* fp = fopen(filename, "r");
    // 判断文件是否打开成功
    if (fp == NULL && fseek(fp, offset, SEEK_SET) != 0) {
        printf("打开文件失败!\n");
        return 0;
    }

    int32_t ret = fread(str, sizeof(char), fsize - offset, fp);
    str[ret] = '\0';
    // 关闭文件
    fclose(fp);
    return ret;
}

char* readFile(const char* id, uint32_t offset, uint32_t* length)
{
    if (!isStart) {
        ESP_LOGE(TAG, "Cache is not initilize.");
        return NULL;
    }
    char* source = NULL;
    uint32_t size = get(cache, id, &source); // 读取缓存
    if (size > 0) *length = size;
    else {                                   // 无缓存,读取文件加入缓存
        long fsize = getFileSize(id) + 1;
        char* buffer = malloc(fsize);
        int32_t ret = _readFile(id, 0, buffer, fsize); // 读取文件
        if (ret > 0)
            insert(cache, id, buffer, fsize);       // 加入缓存
        free(buffer);
        if (ret > 0)
            return readFile(id, offset, length);
        else return NULL;
    }
    return source;
}

int writeFile(const char* filename, str_ptr_t* str)
{
    if (!isStart) {
        ESP_LOGE(TAG, "Cache is not initilize.");
        return -1;
    }
    FILE* fp = fopen(filename, "w");
    // 判断文件是否打开成功
    if (fp == NULL && fseek(fp, 0, SEEK_SET) != 0) {
        printf("打开文件失败!\n");
        return 0;
    }

    uint32_t ret = fwrite(str->start, sizeof(char), str->end - str->start, fp);
    // 关闭文件
    fclose(fp);
    return ret;
}

int cleanCache(const uint8_t cache_area, size_t size)
{
    // Ensure the aligned offset doesn't exceed the partition size
    if (size > partition->size) {
        ESP_LOGE("saveCache", "Insufficient space in partition");
        return -1;
    }
    uint32_t eraseSize = ALIGN_UP(size, partition->erase_size);;
    ESP_ERROR_CHECK(esp_partition_erase_range(partition, CACHE_AREA[cache_area], eraseSize));
    return 0;
}

int getCache(const uint8_t cache_area, str_ptr_t* str, uint32_t str_size, uint32_t offset)
{
    if (partition == NULL)return 1;
    ESP_ERROR_CHECK(esp_partition_read(partition, CACHE_AREA[cache_area] + offset, str->start, str_size));
    str->end = str->start + str_size;
    // printf("read %lu: %.*s\n", offset, 100, str->start);
    return 0;
}

int saveCache(const uint8_t cache_area, str_ptr_t* str, uint32_t offset)
{
    if (partition == NULL)return 1;
    ESP_LOGD(TAG, "write off=%lu l=%u data: %.*s\n", offset, STR_LEN(str), 20, str->start);
    ESP_ERROR_CHECK(esp_partition_write(partition, CACHE_AREA[cache_area] + offset, str->start, STR_LEN(str)));
    return 0;
}
