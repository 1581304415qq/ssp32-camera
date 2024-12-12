#include "util.h"
#include <string.h>
#include <stdio.h>
char* removeFirstLineBreak(char* str)
{
    while (*str == '\r' || *str == '\n')
        str++;
    return str;
}
void find_str_between(const char* text, const char* delim_s, const char* delim_e, char** start, char** end)
{
    // 找到开始标记的位置
    const char* start_pos = strstr(text, delim_s);
    if (start_pos == NULL) {
        *start = NULL;
        *end = NULL;
        return; // 没有找到开始标记
    }
    start_pos += strlen(delim_s); // 移动指针到开始标记之后的位置
    // 找到结束标记的位置
    const char* end_pos = strstr(start_pos, delim_e);
    if (end_pos == NULL) {
        *end = NULL;
        return; // 没有找到结束标记
    }

    // 返回中间内容的起始指针
    *start = (char*)start_pos;
    *end = (char*)end_pos;
}

int brute_force(const char* pattern, int m, const char* txt, int n) {
    int i, j;
    for (i = 0; i <= n - m; i++) {
        for (j = 0; j < m; j++) {
            if (txt[i + j] != pattern[j])
                break;
        }
        if (j == m)
            return i;  // 匹配成功，返回起始位置
    }
    return -1;  // 匹配失败
}

bool find_between(
    const char* src, const uint32_t src_l,
    const char* delim_s, uint32_t s_l,
    const char* delim_e, uint32_t e_l,
    char** start, char** end)
{
    int i = brute_force(delim_s, s_l, src, src_l);
    if (i < 0)return false;
    *start = src + i + s_l;
    i = brute_force(delim_e, e_l, src, src_l);
    if (i < 0)return false;
    *end = src + i;
    // printf("ss=%lu,ee=%lu\n", (uint32_t)*start, (uint32_t)*end);
    return true;
}

void print_str(const char* tag, str_ptr_t str)
{
    size_t length = str.end - str.start;
    printf("%s%.*s", tag, (int)length, str.start); // 打印从start到end之间的内容
}

bool window_sliding(char* a, char* b, int len)
{
    for (int i = 0; i < len; i++)
        if (a[i] != b[i])
            return false;
    return true;
}

bool is_end_partial_match(char* a, int al, char* b, int bl)
{
    if (al < 1 || bl < 1) return false;
    int i = (bl - al > 0) ? al - bl : 0;
    for (; i < bl; i++)
        if (a[al - bl + i] == b[0] && window_sliding(&a[al - bl + i + 1], &b[1], bl - i - 1)) // 窗口滑动检查
            return true;
    return false;
}

bool is_start_partial_match(char* a, int al, char* b, int bl)
{
    if (al < 1 || bl < 1) return false;
    int i = bl > al ? al : bl;
    for (; i >= 0; i--)
        if (a[i] == b[bl] && window_sliding(&a[0], &b[0], bl - i - 1))
            return true;
    return false;
}

void to_hex_str(unsigned char* data, int len, char* hex_str) {
    static const char hex_digits[] = "0123456789abcdef";
    for (int i = 0; i < len; i++) {
        hex_str[i * 2] = hex_digits[data[i] >> 4];
        hex_str[i * 2 + 1] = hex_digits[data[i] & 0x0F];
    }
    hex_str[len * 2] = '\0';
}