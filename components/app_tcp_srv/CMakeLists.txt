idf_component_register(SRCS "app_tcp_srv.c"
                    INCLUDE_DIRS "."
                    REQUIRES lwip app_config app_uart_srv)
