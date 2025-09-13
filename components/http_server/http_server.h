#pragma once

#include <stdint.h>
#include "esp_err.h"

typedef char*(*readFile_t)(const char* filename, uint32_t offset, uint32_t* str_len);

void http_read_file_hook(readFile_t hook);
esp_err_t http_init(const char* base_path);
esp_err_t start_http_server(void);
esp_err_t stop_http_server(void);
