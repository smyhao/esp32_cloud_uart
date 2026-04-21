idf_component_register(SRCS "app_boot_mode.c"
                    INCLUDE_DIRS "."
                    REQUIRES nvs_flash esp_timer app_config)
