#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "util.h"

#define HTML_BASE_PATH "/html"

enum {
    CACHE_AREA_0 = 0,
    CACHE_AREA_1,
    CACHE_AREA_2,
};

void cache_init(void);
void cache_deinit(void);
bool cache_test(void);

// uint32_t readFile(const char* filename, uint32_t offset, char* str, uint32_t str_size);
// uint32_t writeCache(const char* filename, uint32_t offset, char* str, uint32_t str_size);
char* readFile(const char* id, uint32_t offset, uint32_t* length);
int writeFile(const char* filename, str_ptr_t* str);
int cleanCache(const uint8_t cache_area, size_t size);
int saveCache(const uint8_t cache_area, str_ptr_t* str, uint32_t offset);
int getCache(const uint8_t cache_area, str_ptr_t* str, uint32_t str_size, uint32_t offset);
void* mmap(size_t size);
