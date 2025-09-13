#ifndef _STORAGE_H
#define _STORAGE_H

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>

#define PASSWORD    "password"
#define TOKEN       "token"
#define BUFFER      "buffer_size"
#define AUDIO       "audio"

void storage_init();
void storage_destory();
int storage_read(const char* key, uint8_t* value, uint32_t value_length);
int storage_write(const char* key, uint8_t* value, uint8_t value_length);

#define SD_MOUND_POINT "/sdcard"

void init_storage_sd();
FILE* open_file(char* file_name);
int save_file(char* buf, size_t len, FILE* file);
int close_file(FILE* file);

#endif