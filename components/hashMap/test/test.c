#include <stdio.h>
#include <string.h>
#include "../hash_map.h"

// 测试
int main() {
    HashTable* table = create_table(100);

    insert(table, "name", "Alice", strlen("Alice") + 1);
    insert(table, "age", "25", strlen("25") + 1);
    insert(table, "city", "Wonderland", strlen("Wonderland") + 1);
    print_table(table);

    char* name, * age, * city;
    if (get(table, "name", &name) > 0
        && get(table, "age", &age)
        && get(table, "city", &city)) {
        printf("name: %s\n", name);
        printf("age: %s\n", age);
        printf("city: %s\n", city);
    }

    delete(table, "age");
    if (get(table, "age", &age) > 0)
        printf("age after deletion: %s\n", age);

    clear(table);
    if (get(table, "city", &city) > 0)
        printf("city: %s\n", city);

    insert(table, "city", "Wonderland", strlen("Wonderland") + 1);
    if (get(table, "city", &city) > 0)
        printf("city: %s\n", city);

    destroy_table(table);
    printf("tbsize:%d\n", table->size);

    return 0;
}