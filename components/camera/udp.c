#include "udp.h"
#include <string.h>
#include <sys/param.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "lwip/err.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include <lwip/netdb.h>
#include "esp_camera.h"
#include "esp_timer.h"
#include "storage.h"

#define CHUNK_SIZE 1024
// #define SAVE_PIC

static const char* TAG = "UDP client";
#define min(a,b) (a) > (b) ? (b) : (a) 

static bool isStart = false;
bool test_udp()
{
    return isStart;
}

#define CONFIG_EXAMPLE_IPV4
#define HEADER "Content-Type:%s\r\nContent-disposition inline; filename=%s\r\nContent-length:%u\r\n\r\n"


static TaskHandle_t xHandle = NULL;
static char HOST_IP_ADDR[16];
static int16_t PORT;
static uint32_t delay = 1000;

static void udp_task(void* pvParameters)
{
    char rx_buffer[128];
    char addr_str[128];
    int addr_family;
    int ip_protocol;

#ifdef CONFIG_EXAMPLE_IPV4
    struct sockaddr_in dest_addr;
    dest_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(PORT);
    addr_family = AF_INET;
    ip_protocol = IPPROTO_IP;
    inet_ntoa_r(dest_addr.sin_addr, addr_str, sizeof(addr_str) - 1);


    struct sockaddr_in source_addr;
    source_addr.sin_addr.s_addr = inet_addr(HOST_IP_ADDR);
    source_addr.sin_family = AF_INET;
    source_addr.sin_port = htons(PORT);
    addr_family = AF_INET;
    ip_protocol = IPPROTO_IP;
    inet_ntoa_r(source_addr.sin_addr, addr_str, sizeof(addr_str) - 1);
#else // IPV6
    struct sockaddr_in6 dest_addr;
    bzero(&dest_addr.sin6_addr.un, sizeof(dest_addr.sin6_addr.un));
    dest_addr.sin6_family = AF_INET6;
    dest_addr.sin6_port = htons(PORT);
    addr_family = AF_INET6;
    ip_protocol = IPPROTO_IPV6;
    inet6_ntoa_r(dest_addr.sin6_addr, addr_str, sizeof(addr_str) - 1);
#endif

    int sock = socket(addr_family, SOCK_DGRAM, ip_protocol);
    if (sock < 0) {
        ESP_LOGE(TAG, "Unable to create socket: errno %d", errno);
        goto end;
    }
    ESP_LOGI(TAG, "Socket created");

    int err = bind(sock, (struct sockaddr*)&dest_addr, sizeof(dest_addr));
    if (err < 0) {
        ESP_LOGE(TAG, "Socket unable to bind: errno %d", errno);
    }
    ESP_LOGI(TAG, "Socket bound,ip %s, port %d", HOST_IP_ADDR, PORT);

    for (;;) {
#ifdef SAVE_PIC
        time_t now;
        time(&now);
        struct tm* timeinfo = gmtime(&now);
        char pic_name[80];
        // strftime(pic_name, sizeof(pic_name), "%a%d%b%Y%H%M%S.jpg", timeinfo);
        strftime(pic_name, sizeof(pic_name), "%Y%H%M%S.jpg", timeinfo);
        FILE* pic_file = open_file(pic_name);   // open file
        if (pic_file == NULL) {
            ESP_LOGE(TAG, "Failed to open file for writing.");
        }
#endif

        camera_fb_t* pic = esp_camera_fb_get();

        char* header;
        asprintf(&header, HEADER, "image/jpeg", "capture.jpg", pic->len);
        int err = sendto(sock, header, strlen(header), 0, (struct sockaddr*)&source_addr, sizeof(source_addr));
        free(header);

        // image data
        uint32_t total = 0, flags = 0;
        while (total < pic->len) {
            size_t len = min(pic->len - total, CHUNK_SIZE);
            // ESP_LOGI(TAG, "send total=%lu piclen=%d len=%d", total, pic->len, len);
#ifdef SAVE_PIC
// save picture to sdcard
            if (pic_file != NULL)save_file((char*)pic->buf + total, len, pic_file);
#endif SAVE_PIC
            retry :
            err = sendto(sock, pic->buf + total, len, flags, (struct sockaddr*)&source_addr, sizeof(source_addr));
            if (err < 0) {
                ESP_LOGD(TAG, "Error occurred during frame sending: errno %d", errno);
                vTaskDelay(pdMS_TO_TICKS(100));
                goto retry;
            }
            total += len;
        }
#ifdef SAVE_PIC
        close_file(pic_file);   // close file
#endif SAVE_PIC

        do { err = sendto(sock, "\r\n", 2, 0, (struct sockaddr*)&source_addr, sizeof(source_addr)); } while (err < 0);
        esp_camera_fb_return(pic);

        if (delay > 0)
            vTaskDelay(pdMS_TO_TICKS(delay));

    }

end:
    if (sock != -1) {
        ESP_LOGE(TAG, "Shutting down socket and restarting...");
        shutdown(sock, 0);
        close(sock);
    }
    vTaskDelete(NULL);
}

int start_udp(char* ip, uint16_t port)
{
    PORT = port;
    memcpy(HOST_IP_ADDR, ip, strlen(ip) + 1);
    if (xTaskCreatePinnedToCore(udp_task, "udp_task", 1024 * 30, NULL, 5, &xHandle, 1) == pdPASS)
        isStart = true;
    else
        isStart = false;
    return isStart;
}

void stop_udp()
{
    vTaskDelete(xHandle);
    isStart = false;
}