set(CLOUD_UART_CORE_SRC_DIRS
    app_config
    app_boot_mode
    app_cli
    app_wifi
    app_uart_srv
    app_tcp_srv
    app_udp_discovery
    app_target_ctrl
    app_ota
    app_status_led)

set(CLOUD_UART_CORE_INCLUDE_DIRS
    app_config
    app_boot_mode
    app_cli
    app_wifi
    app_uart_srv
    app_tcp_srv
    app_udp_discovery
    app_target_ctrl
    app_ota
    app_status_led)

set(CLOUD_UART_CORE_REQUIRES
    nvs_flash
    esp_timer
    console
    esp_wifi
    esp_event
    esp_netif
    driver
    esp_ringbuf
    lwip
    esp_driver_rmt
    esp_http_client
    esp_https_ota
    app_update
    mbedtls)

idf_component_register(
    SRC_DIRS ${CLOUD_UART_CORE_SRC_DIRS}
    INCLUDE_DIRS ${CLOUD_UART_CORE_INCLUDE_DIRS}
    REQUIRES ${CLOUD_UART_CORE_REQUIRES})
