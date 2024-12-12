#pragma once
#include <stdint.h>

void wifi_init_sta(void);
void wifi_deinit_sta(void);
int wifi_write(char* data, uint32_t data_len);
uint32_t wifi_read(char* data, uint32_t data_size);