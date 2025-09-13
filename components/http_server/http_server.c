#include "http_server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "file_serving_common.h"
#include "parse_part.h"
#include "util.h"
#include "cache.h"
#include "storage.h"
#include "ota.h"
#include "cJSON.h"


static void    api_event_handler(char* id, char* query, char* content);


/* Scratch buffer size */
#define ESP_VFS_PATH_MAX 15
#define SCRATCH_BUFSIZE  1024
#define FILE_PATH_MAX (ESP_VFS_PATH_MAX + CONFIG_SPIFFS_OBJ_NAME_LEN)

/* Max size of an individual file. Make sure this
 * value is same as that set in upload_script.html */
#define MAX_FILE_SIZE   (2*1024*1024) // 2MB
#define MAX_FILE_SIZE_STR "2MB"

#define TAG "Http Server"
#define PORT 80
#define TIMEOUT 5
#define MAX_URI_HANDLERS 15

struct file_server_data {
    /* Base path of file storage */
    char base_path[ESP_VFS_PATH_MAX + 1];
    /* Scratch buffer for temporary storage during file transfer */
    char scratch[SCRATCH_BUFSIZE];
};

static bool isStart = false;
bool http_test(void)
{
    return isStart;
}

httpd_handle_t server = NULL;
static struct file_server_data* server_data = NULL;
httpd_config_t config = HTTPD_DEFAULT_CONFIG();


#define GET_RESOURCE(name) char* buff;uint32_t ret;\
    do {    \
        char path[128];\
        sprintf(path, "%s/%s", server_data->base_path, name);\
        buff = get_resouce(path, &ret);\
    }while(0)

typedef esp_err_t(*handler_t)(httpd_req_t* r);

static esp_err_t _404_not_found(httpd_req_t* req)
{
    ESP_LOGW(TAG, "not found!");
    GET_RESOURCE("404.html");
    if (ret > 0) {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        httpd_resp_send(req, (const char*)buff, ret);
        return ESP_OK;
    }
    return ESP_FAIL;
}

static void REGISTER(httpd_method_t method, const char* uri, handler_t callback)
{
    httpd_uri_t httpd_uri = {
    .uri = uri,  // Match all URIs of type /path/to/file
    .method = method,
    .handler = callback,
    .user_ctx = server_data    // Pass server data as context
    };
    httpd_register_uri_handler(server, &httpd_uri);
}

static esp_err_t favicon_handle(httpd_req_t* req)
{
    GET_RESOURCE("favicon.ico");
    if (buff == NULL) {
        httpd_resp_send_404(req);
        return ESP_FAIL;
    }
    else {
        httpd_resp_set_type(req, "image/x-icon");
        httpd_resp_send(req, (const char*)buff, ret);
        return ESP_OK;
    }
}

static esp_err_t root_handle(httpd_req_t* req)
{
    GET_RESOURCE("index.html");
    if (ret > 0) {
        httpd_resp_set_type(req, "text/html; charset=utf-8");
        httpd_resp_send(req, (const char*)buff, ret);
        return ESP_OK;
    }
    return ESP_FAIL;
}

static esp_err_t api_handle(httpd_req_t* req)
{
    // URL路径
    char filepath[FILE_PATH_MAX] = { 0 };
    const char* id = get_path_from_uri(filepath, ((struct file_server_data*)req->user_ctx)->base_path,
        req->uri + sizeof("/api") - 1, sizeof(filepath));
    printf("%s get api id=%s, filepath=%s\n", TAG, id, filepath);

    // URL参数
    // 查询参数缓冲区
    char query_buffer[100] = { 0 };
    // 获取查询字符串长度
    size_t query_len = httpd_req_get_url_query_len(req);
    if (query_len > 0) {
        // 确保缓冲区大小足够
        if (query_len >= sizeof(query_buffer)) {
            ESP_LOGE(TAG, "Query string too long");
            return ESP_FAIL;
        }

        // 获取完整的查询字符串
        if (httpd_req_get_url_query_str(req, query_buffer, sizeof(query_buffer)) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to get query string");
            return ESP_FAIL;
        }

        ESP_LOGI(TAG, "Full Query String: %s", query_buffer);
    }

    // POST数据
    char content[256];
    size_t recv_size = MIN(req->content_len, sizeof(content));

    // 读取请求体
    int ret = httpd_req_recv(req, content, recv_size);
    if (ret <= 0) {
        // 处理接收错误
        if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
            // 超时错误处理
            // httpd_resp_send_408(req);
        }
        // return ESP_FAIL;
    }
    else {
        // 确保字符串以 null 结尾
        content[ret] = '\0';
        ESP_LOGD(TAG, "Recv %s", content);
    }

    // 分发请求处理
    api_event_handler(id, query_buffer, content);

    httpd_resp_set_status(req, "200 OK");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

static int read_header_name(struct parser* p, const char* at, size_t length)
{
    printf("%.*s: ", length, at);
    return 0;
}

static int read_header_value(struct parser* p, const char* at, size_t length)
{
    printf("%.*s\n", length, at);
    return 0;
}

// OTA
static void data_handle(struct parser* p, char* str, size_t len)
{
    /* Write buffer content to file on storage */
    str_ptr_t str_ptr = { str, str + len };
    if (len > 0 && (0 != saveCache(0, &str_ptr, p->recv_count))) {
        ESP_LOGE(TAG, "File write failed!");
    }
    printf("data handle len %u count %u\n", len, p->recv_count);
    // printf("%.*s", len, str);

    p->recv_count += len;
}

void ota_handle_task()
{
    // led_set_state(LED_SYS, ON);

    size_t ota_buffer_length;
    storage_read(BUFFER, &ota_buffer_length, sizeof(size_t));
    ota_ready(ota_buffer_length);
    size_t offset = 0;
    char buff[SCRATCH_BUFSIZE];
    str_ptr_t str = { buff, buff };
    while (offset != ota_buffer_length)
    {
        int ret = getCache(0, &str, MIN(SCRATCH_BUFSIZE, ota_buffer_length - offset), offset);
        if (ret == 0 && STR_LEN(&str) > 0) {
            size_t chunksize = STR_LEN(&str);
            ESP_LOGI(TAG, "OTA chunksize size : %d", chunksize);
            ota(buff, chunksize, offset);
            offset += chunksize;
        }
    }

    ota_end(true);
    vTaskDelete(NULL);
}

static void complect_handle(struct parser* p)
{
    ESP_LOGI(TAG, "http recv %d data\n", p->recv_count);

    storage_write(BUFFER, &p->recv_count, sizeof(size_t));
    xTaskCreate(ota_handle_task, "ota_handle_task", 10240, NULL, 10, NULL);
}

static esp_err_t update_handle(httpd_req_t* req)
{
    // size检查
    if (req->content_len > MAX_FILE_SIZE) {
        ESP_LOGE(TAG, "File too large : %d bytes", req->content_len);
        /* Respond with 400 Bad Request */
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
            "File size must be less than "
            MAX_FILE_SIZE_STR "!");
        /* Return failure to close underlying connection else the
         * incoming file content will keep the socket busy */
        return ESP_FAIL;
    }

    int content_len = httpd_req_get_hdr_value_len(req, "Content-Type") + 1;
    char* content_type = NULL, * boundary = NULL;
    if (content_len > 1) {
        content_type = malloc(content_len);
        ESP_RETURN_ON_FALSE(content_type, ESP_ERR_NO_MEM, TAG, "buffer alloc failed");
        if (httpd_req_get_hdr_value_str(req, "Content-Type", content_type, content_len) == ESP_OK) {
            ESP_LOGI(TAG, "Found header => Content-Type: %s", content_type);
            boundary = strstr(content_type, "boundary=");
            if (boundary == NULL) {
                free(content_type);
                return ESP_FAIL;
            }
            boundary += strlen("boundary=");
        }
    }
    else {
        return ESP_FAIL;
    }
    printf(LOG_FMT("boundray=%s"), boundary);

    struct parser parser;
    parser_init(&parser, boundary, SCRATCH_BUFSIZE,
        read_header_name,
        read_header_value,
        data_handle,
        complect_handle);


    free(content_type);
    char* buf = ((struct file_server_data*)req->user_ctx)->scratch;
    int received;
    int remaining = req->content_len;
    parser.content_length = req->content_len;
    cleanCache(0, remaining);
    while (remaining > 0) {
        ESP_LOGD(TAG, "Remaining size : %d", remaining);
        /* Receive the file part by part into a buffer */
        if ((received = httpd_req_recv(req, buf, MIN(remaining, SCRATCH_BUFSIZE))) <= 0) {
            if (received == HTTPD_SOCK_ERR_TIMEOUT) {
                /* Retry if timeout occurred */
                continue;
            }

            ESP_LOGE(TAG, "File reception failed!");
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to receive file");
            return ESP_FAIL;
        }

        // printf("\033[33m%.*s\033[0m", received, buf);
        parse_part(&parser, buf, received);

        /* Keep track of remaining size of
         * the file left to be uploaded */
        remaining -= received;
    }
    ESP_LOGI(TAG, "Update file reception complete");
    httpd_resp_sendstr(req, "File uploaded successfully");

    parser_free(&parser);

    return ESP_OK;
}

static esp_err_t upload_handle(httpd_req_t* req)
{
    const char* filename = "";
    if (!filename) {
        ESP_LOGE(TAG, "Filename is too long");
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename too long");
        return ESP_FAIL;
    }

    /* File cannot be larger than a limit */
    if (req->content_len > MAX_FILE_SIZE) {
        ESP_LOGE(TAG, "File too large : %d bytes", req->content_len);
        /* Respond with 400 Bad Request */
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
            "File size must be less than "
            MAX_FILE_SIZE_STR "!");
        /* Return failure to close underlying connection else the
         * incoming file content will keep the socket busy */
        return ESP_FAIL;
    }

    char* buf = ((struct file_server_data*)req->user_ctx)->scratch;
    int received;
    int remaining = req->content_len;
    cleanCache(0, remaining);
    while (remaining > 0) {
        ESP_LOGD(TAG, "Remaining size : %d", remaining);
        /* Receive the file part by part into a buffer */
        if ((received = httpd_req_recv(req, buf, MIN(remaining, SCRATCH_BUFSIZE))) <= 0) {
            if (received == HTTPD_SOCK_ERR_TIMEOUT) {
                /* Retry if timeout occurred */
                continue;
            }

            ESP_LOGE(TAG, "File reception failed!");
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to receive file");
            return ESP_FAIL;
        }

        /* Write buffer content to file on storage */
        str_ptr_t str = { buf, buf + received };
        if (received && (0 != saveCache(0, &str, req->content_len - remaining))) {
            ESP_LOGE(TAG, "File write failed!");
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to write file to storage");
            return ESP_FAIL;
        }

        /* Keep track of remaining size of
         * the file left to be uploaded */
        remaining -= received;
    }
    ESP_LOGI(TAG, "File reception complete");
    // httpd_resp_set_status(req, "303 See Other");
    // httpd_resp_set_hdr(req, "Location", "/");
    httpd_resp_sendstr(req, "File uploaded successfully");

    storage_write(BUFFER, &req->content_len, sizeof(size_t));
    return ESP_OK;
}

static esp_err_t download_handle(httpd_req_t* req)
{
    char file_path[FILE_PATH_MAX];
    const char* filetype = get_path_from_uri(file_path, ((struct file_server_data*)req->user_ctx)->base_path,
        req->uri + sizeof("/download") - 1, sizeof(file_path));
    printf("%s get key filetype=%s\n", TAG, filetype);
    //
    //  todo download
    //  
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static esp_err_t task_handle(httpd_req_t* req)
{
    // char* param = req.uri.param;
    // int id = param.id;
    // switch (id)
    // {
    // case 0:
    //     task_clean();
    //     break;
    // case 1:

    //    task_add();
    //     break;

    // default:
    //     break;
    // }
    return ESP_FAIL;
}

static void register_handler(void)
{
    REGISTER(HTTP_GET, "/favicon.ico", favicon_handle);
    REGISTER(HTTP_GET, "/", root_handle);
    REGISTER(HTTP_GET, "/index.html", root_handle);

    REGISTER(HTTP_GET, "/api/*", api_handle);
    REGISTER(HTTP_POST, "/api/*", api_handle);
    REGISTER(HTTP_POST, "/update", update_handle);
    REGISTER(HTTP_GET, "/download/*", download_handle);
    REGISTER(HTTP_POST, "/upload", upload_handle);


}

esp_err_t http_init(const char* base_path)
{
    if (server_data) {
        ESP_LOGE(TAG, "File server already inited");
        return ESP_ERR_INVALID_STATE;
    }

    /* Allocate memory for server data */
    server_data = calloc(1, sizeof(struct file_server_data));
    if (!server_data) {
        ESP_LOGE(TAG, "Failed to allocate memory for server data");
        return ESP_ERR_NO_MEM;
    }
    strlcpy(server_data->base_path, base_path,
        sizeof(server_data->base_path));
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.max_uri_handlers = MAX_URI_HANDLERS;
    config.stack_size = 5 * 1024;
    return ESP_OK;
}

esp_err_t start_http_server(void)
{
    ESP_LOGI(TAG, "Starting HTTP Server on port: '%d'", config.server_port);
    esp_err_t ret = httpd_start(&server, &config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start http server! err=%d", ret);
        return ESP_FAIL;
    }

    register_handler();

    isStart = true;
    return ESP_OK;
}

esp_err_t stop_http_server(void)
{
    ESP_LOGI(TAG, "Stoping HTTP Server");
    if (httpd_stop(&server) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to stop file server!");
        return ESP_FAIL;
    }
    isStart = false;
    return ESP_OK;
}

#include "camera.h"
#include "station.h"

static void api_event_handler(char* id, char* query, char* content)
{
    ESP_LOGI(TAG, "[%s] id=%s ,query=%s ,content=%s", __FUNCTION__, id, query, content);
    if (!strcmp(id, "/get-device-status")) {
        // 解析查询参数
        char param[32];
        if (httpd_query_key_value(query, "value", param, sizeof(param)) == ESP_OK) {
            ESP_LOGI(TAG, "value参数值: %s", param);
        }
        bool camera_enable = camera_test();
        bool bluetooth_enable = false;//bluetooth_test();
        bool wifi_enable = wifi_test();
        char* ssid = wifi_get_ssid();
        char* password = wifi_get_password();
        
#define status_fmt "{\"bluetooth\":{\"enabled\":%s},\"wifi\":{\"enabled\":%s,\"ssid\":\"%s\",\"password\":\"%s\"},\"camera\":{\"enabled\":%s,\"mode\":\"%s\"}}"
        char* status[512];
        int ret = snprintf(status, sizeof(status), status_fmt,
            bluetooth_enable ? "true" : "false",
            wifi_enable ? "true" : "false",
            ssid, password,
            camera_enable ? "true" : "false", "HD"
        );

    }
    else if (!strcmp(id, "/apply-settings")) {
        cJSON* root = cJSON_Parse(content);
        if (root == NULL)return;

        cJSON* bluetooth = cJSON_GetObjectItem(root, "bluetooth");
        if (bluetooth != NULL) {
            cJSON* enabled = cJSON_GetObjectItem(bluetooth, "enabled");
            // if (enabled && cJSON_IsTrue(enabled))
            //     bluetooth_start();
            // else
            //     bluetooth_stop();
        }

        cJSON* wifi = cJSON_GetObjectItem(root, "wifi");
        if (wifi != NULL) {
            cJSON* enabled = cJSON_GetObjectItem(wifi, "enabled");
            if (enabled && cJSON_IsTrue(enabled))
                wifi_start_sta();
            else
                wifi_stop_sta();

            cJSON* ssid = cJSON_GetObjectItem(wifi, "ssid");
            cJSON* password = cJSON_GetObjectItem(wifi, "password");
            if (ssid && strlen(ssid->valuestring) > 0 &&
                password && strlen(password->valuestring) > 0) {
                // wifi_set_ssid_password(ssid->valuestring, password->valuestring);
            }
        }

        cJSON* camera = cJSON_GetObjectItem(root, "camera");
        if (camera != NULL) {
            cJSON* enabled = cJSON_GetObjectItem(camera, "enabled");
            if (enabled && cJSON_IsTrue(enabled)) {
                int camera_ret = camera_start();
            }
            else
                camera_stop();

            cJSON* mode = cJSON_GetObjectItem(camera, "mode");

            if (mode != NULL) {
                if (!strcmp(mode->valuestring, "SD")) {}
                else if (!strcmp(mode->valuestring, "HD")) {}
                else if (!strcmp(mode->valuestring, "FHD")) {}
                else {}
            }
        }


        cJSON_Delete(root);
    }

}
