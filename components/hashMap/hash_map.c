#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hash_map.h"

// 哈希函数
unsigned int hash(const char* key, int size) {
    unsigned int hash = 0;
    while (*key) {
        hash = (hash << 5) + *key++;
    }
    return hash % size;
}

// 创建哈希表
HashTable* create_table(int size) {
    HashTable* table = (HashTable*)malloc(sizeof(HashTable));
    table->buckets = (KeyValuePair**)malloc(sizeof(KeyValuePair*) * size);
    table->size = size;

    for (int i = 0; i < size; i++) {
        table->buckets[i] = NULL;
    }

    return table;
}

// 插入键值对
void insert(HashTable* table, const char* key, const char* value, const uint32_t value_l) {
    unsigned int index = hash(key, table->size);
    KeyValuePair* new_pair = (KeyValuePair*)malloc(sizeof(KeyValuePair));
    new_pair->key = strdup(key);
    new_pair->value = malloc(value_l);
    new_pair->value_l = value_l;
    memcpy(new_pair->value, value, value_l);
    new_pair->next = table->buckets[index];
    table->buckets[index] = new_pair;
}

// 获取值
uint32_t get(HashTable* table, const char* key, char** value) {
    unsigned int index = hash(key, table->size);
    KeyValuePair* pair = table->buckets[index];
    while (pair != NULL) {
        if (strcmp(pair->key, key) == 0) {
            *value = pair->value;
            return pair->value_l;
        }
        pair = pair->next;
    }
    return 0;
}

// 删除键值对
void delete(HashTable* table, const char* key) {
    unsigned int index = hash(key, table->size);
    KeyValuePair* pair = table->buckets[index];
    KeyValuePair* prev = NULL;

    while (pair != NULL) {
        if (strcmp(pair->key, key) == 0) {
            if (prev == NULL) {
                table->buckets[index] = pair->next;
            }
            else {
                prev->next = pair->next;
            }
            free(pair->key);
            free(pair->value);
            free(pair);
            return;
        }
        prev = pair;
        pair = pair->next;
    }
}

// 更新值
void update(HashTable* table, const char* key, const char* new_value, const uint32_t new_value_l) {
    unsigned int index = hash(key, table->size);
    KeyValuePair* pair = table->buckets[index];

    while (pair != NULL) {
        if (strcmp(pair->key, key) == 0) {
            free(pair->value);
            pair->value = strdup(new_value);
            pair->value_l = new_value_l;
            return;
        }
        pair = pair->next;
    }

    // If the key is not found, you can choose to insert a new key-value pair
    // or do nothing.
    insert(table, key, new_value, new_value_l);
    // printf("Key '%s' not found.\n", key);
}

// 清除哈希表
void clear(HashTable* table) {
    for (int i = 0; i < table->size; i++) {
        KeyValuePair* pair = table->buckets[i];
        while (pair != NULL) {
            KeyValuePair* temp = pair;
            pair = pair->next;
            free(temp->key);
            free(temp->value);
            free(temp);
        }
        table->buckets[i] = NULL;
    }
}

void foreach(HashTable* table, void (*callback)(char* key, char* value, uint32_t value_l)) {
    for (int i = 0; i < table->size; i++) {
        KeyValuePair* pair = table->buckets[i];
        while (pair != NULL) {
            KeyValuePair* temp = pair;
            pair = pair->next;
            callback(temp->key, temp->value, temp->value_l);
        }
        table->buckets[i] = NULL;
    }
}

// 销毁哈希表
void destroy_table(HashTable* table) {
    clear(table);
    free(table->buckets);
    free(table);
}

void print_table(HashTable* table) {
    printf("===========table===========\n");
    for (int i = 0; i < table->size; i++) {
        KeyValuePair* pair = table->buckets[i];
        while (pair != NULL) {
            KeyValuePair* temp = pair;
            pair = pair->next;
            printf("key:%s value:%s\n", temp->key, temp->value);
        }
    }
    printf("===========table end=======\n");
}