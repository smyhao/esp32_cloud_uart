idf_component_register(SRCS "app_uart_srv.c"
                    INCLUDE_DIRS "."
                    REQUIRES driver esp_ringbuf app_config)
