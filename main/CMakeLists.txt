idf_component_register(SRCS "esp32s3-singlecampage.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp32-camera esp_http_server esp_wifi nvs_flash esp_psram driver sdmmc fatfs vfs)
