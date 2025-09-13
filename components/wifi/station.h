#pragma once
#include <stdint.h>
#include <stdbool.h>

bool wifi_test();

void wifi_init_sta(void);
void wifi_deinit_sta(void);
void wifi_start_sta();
void wifi_stop_sta();

void wifi_set_ssid_password(const char* ssid, const char* password);

char* wifi_get_ssid();
char* wifi_get_password();

int wifi_write(char* data, uint32_t data_len);
uint32_t wifi_read(char* data, uint32_t data_size);