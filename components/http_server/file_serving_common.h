#pragma once

#include "http_server.h"

#define MIN(a,b) (a)>(b)?(b):(a) 

char* get_resouce(const char* path, uint32_t* data_len);

// #define HEX
inline void print_client_data(const char* str, const uint32_t len) {
#ifdef HEX
    for (size_t i = 0; i < len; i++)
        printf("%02x ", str[i]);
#else
    printf("\nClient: %lu\n", len);
    printf("%.*s\n", (int)len, str);
#endif
    printf("\n\n");
}

const char* get_path_from_uri(char* dest, const char* base_path, const char* uri, size_t destsize);
