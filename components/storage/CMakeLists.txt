idf_component_register(SRCS "storage.c" "storage_sd.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES nvs_flash fatfs sdmmc
                    )