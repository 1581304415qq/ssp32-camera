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
    ESP_LOGI(TAG, "Socket bound, port %d", PORT);

    for (;;) {
        camera_fb_t* pic = esp_camera_fb_get();

        // head
        char* header;
        asprintf(&header, HEADER, "image/jpeg", "capture.jpg", pic->len);
        int err = sendto(sock, header, strlen(header), 0, (struct sockaddr*)&source_addr, sizeof(source_addr));
        free(header);

        // image data
        uint32_t total = 0, flags = 0;
        while (total < pic->len) {
            size_t len = min(pic->len - total, 1024);
            ESP_LOGI(TAG, "send total=%ld piclen=%d len=%d", total, pic->len, len);
        retry:
            err = sendto(sock, pic->buf + total, len, flags, (struct sockaddr*)&source_addr, sizeof(source_addr));
            if (err < 0) {
                ESP_LOGE(TAG, "Error occurred during frame sending: errno %d", errno);
                goto retry;
            }
            total += len;
        }

        do { err = sendto(sock, "\r\n", 2, 0, (struct sockaddr*)&source_addr, sizeof(source_addr)); } while (err < 0);
        esp_camera_fb_return(pic);
    }

end:
    if (sock != -1) {
        ESP_LOGE(TAG, "Shutting down socket and restarting...");
        shutdown(sock, 0);
        close(sock);
    }
    vTaskDelete(NULL);
}

void start_udp(char* ip, uint16_t port)
{
    PORT = port;
    memcpy(HOST_IP_ADDR, ip, strlen(ip) + 1);
    if (xTaskCreatePinnedToCore(udp_task, "udp_task", 4096, NULL, 5, &xHandle, 1) == pdPASS)
        isStart = true;
    else
        isStart = false;

}

void stop_udp()
{
    vTaskDelete(xHandle);
    isStart = false;
}