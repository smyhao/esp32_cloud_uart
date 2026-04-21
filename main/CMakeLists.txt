idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES app_config app_boot_mode app_cli app_wifi
                             app_uart_srv app_tcp_srv app_udp_discovery
                             app_target_ctrl app_ota)
