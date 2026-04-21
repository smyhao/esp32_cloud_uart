idf_component_register(SRCS "app_udp_discovery.c"
                    INCLUDE_DIRS "."
                    REQUIRES lwip esp_wifi app_config app_wifi)
