idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS ""
                    REQUIRES nvs_flash esp32-camera wifi storage camera
                    )

# spiffs_create_partition_image(html ../spiffs/html FLASH_IN_PROJECT)
