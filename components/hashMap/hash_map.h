#pragma once
#include <stdint.h>

// 键值对结构体
typedef struct KeyValuePair {
    char* key;
    char* value;
    uint32_t value_l;
    struct KeyValuePair* next;
} KeyValuePair;

// 哈希表结构体
typedef struct HashTable {
    KeyValuePair** buckets;
    int size;
} HashTable;

HashTable* create_table(int size);
void insert(HashTable* table, const char* key, const char* value, const uint32_t value_l);
uint32_t get(HashTable* table, const char* key, char** value);
void update(HashTable* table, const char* key, const char* new_value, const uint32_t new_value_l);
void foreach(HashTable* table, void (*callback)(char* key, char* value, uint32_t value_l));
void clear(HashTable* table);
void delete(HashTable* table, const char* key);
void destroy_table(HashTable* table);
void print_table(HashTable* table);