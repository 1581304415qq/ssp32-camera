idf_component_register(SRCS "camera.c" "bitmap.c" "udp.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp32-camera storage esp_timer
                    )