#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define MAX(a,b) (a)>(b)?(a):(b)
#define MIN(a,b) (a)<(b)?(a):(b)

typedef struct
{
    char* start;
    char* end;
} str_ptr_t;

#define STR_LEN(x) ((x)->end - (x)->start)

void find_str_between(const char* text, const char* delim_s, const char* delim_e, char** start, char** end);
bool find_between(
    const char* src, const uint32_t src_l,
    const char* delim_s, uint32_t s_l,
    const char* delim_e, uint32_t e_l,
    char** start, char** end);
void print_str(const char* tag, str_ptr_t str);

#define BLACK   "\033[30m" //:黑
#define RED     "\033[31m" //:红
#define GREEN   "\033[32m" //:绿
#define YELLOW  "\033[33m" //:黄
#define BLUE    "\033[34m" //:蓝
#define DGREEN  "\033[35m" //:深绿
#define WHITE   "\033[36m" //:白
#define CLOSE_COL   "\033[0m" //:关闭颜色

// #define LOG_FMT(x) "%s " x,TAG
#define LOG_FMT(x) YELLOW"%s"CLOSE_COL": "x"\n" ,TAG

#define ALIGN_UP(x, alignment) (((x) + (alignment) - 1) & ~((alignment) - 1))

// 打印 MD5 值 (十六进制)
#define PRINT_HEX(arr, len) do{          \
    for (int i = 0; i < len; i++) {  \
        printf("%02x", (unsigned char)arr[i]);     \
    }                               \
    printf("\n");                   \
}while (0)

void to_hex_str(unsigned char* data, int len, char* hex_str);
