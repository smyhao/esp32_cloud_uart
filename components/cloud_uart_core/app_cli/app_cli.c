#include "app_cli.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_boot_mode.h"
#include "app_config.h"
#include "app_main.h"
#include "app_ota.h"
#include "app_status_led.h"
#include "app_wifi.h"
#include "driver/gpio.h"
#include "esp_console.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "linenoise/linenoise.h"

static const char *TAG = "app_cli";

static int cmd_help(int argc, char **argv);
static int cmd_show(int argc, char **argv);
static int cmd_save(int argc, char **argv);
static int cmd_reboot(int argc, char **argv);
static int cmd_factory_reset(int argc, char **argv);
static int cmd_set_wifi_ssid(int argc, char **argv);
static int cmd_set_wifi_pass(int argc, char **argv);
static int cmd_set_wifi_mode(int argc, char **argv);
static int cmd_set_wifi_ip(int argc, char **argv);
static int cmd_set_wifi_mask(int argc, char **argv);
static int cmd_set_wifi_gw(int argc, char **argv);
static int cmd_set_uart1_baud(int argc, char **argv);
static int cmd_set_uart2_baud(int argc, char **argv);
static int cmd_set_udp_port(int argc, char **argv);
static int cmd_set_token(int argc, char **argv);
static int cmd_set_device_name(int argc, char **argv);
static int cmd_set_led_enable(int argc, char **argv);
static int cmd_set_led_gpio(int argc, char **argv);
static int cmd_set_led_brightness(int argc, char **argv);
static int cmd_set_led_order(int argc, char **argv);
static int cmd_led_test(int argc, char **argv);
static int cmd_led_rgb(int argc, char **argv);
static int cmd_ota(int argc, char **argv);
static int cmd_ip(int argc, char **argv);
static int cmd_set_admin_user(int argc, char **argv);
static int cmd_set_admin_pass(int argc, char **argv);

static void register_commands(void)
{
    /* Read-only commands — available in all modes */
    const esp_console_cmd_t ro_cmds[] = {
        { .command = "help", .help = "List all commands", .func = &cmd_help },
        { .command = "show", .help = "Show current config", .func = &cmd_show },
        { .command = "ip", .help = "Show current IP address", .func = &cmd_ip },
    };

    /* Modify commands — config / safe mode only */
    const esp_console_cmd_t cfg_cmds[] = {
        { .command = "save", .help = "Save config to NVS", .func = &cmd_save },
        { .command = "reboot", .help = "Reboot device", .func = &cmd_reboot },
        { .command = "factory_reset", .help = "Erase all config and reboot", .func = &cmd_factory_reset },
        { .command = "wifi.ssid", .help = "Set Wi-Fi SSID: wifi.ssid <ssid>", .func = &cmd_set_wifi_ssid },
        { .command = "wifi.pass", .help = "Set Wi-Fi password: wifi.pass <password>", .func = &cmd_set_wifi_pass },
        { .command = "wifi.mode", .help = "Set IP mode: wifi.mode dhcp|static", .func = &cmd_set_wifi_mode },
        { .command = "wifi.ip", .help = "Set static IP: wifi.ip <ip>", .func = &cmd_set_wifi_ip },
        { .command = "wifi.mask", .help = "Set netmask: wifi.mask <mask>", .func = &cmd_set_wifi_mask },
        { .command = "wifi.gw", .help = "Set gateway: wifi.gw <gw>", .func = &cmd_set_wifi_gw },
        { .command = "uart1.baud", .help = "Set UART1 baud rate: uart1.baud <rate>", .func = &cmd_set_uart1_baud },
        { .command = "uart2.baud", .help = "Set UART2 baud rate: uart2.baud <rate>", .func = &cmd_set_uart2_baud },
        { .command = "udp.port", .help = "Set UDP management port: udp.port <1-65535>", .func = &cmd_set_udp_port },
        { .command = "token", .help = "Set admin token: token <value>", .func = &cmd_set_token },
        { .command = "device.name", .help = "Set device name: device.name <name>", .func = &cmd_set_device_name },
        { .command = "admin.user", .help = "Set admin username: admin.user <name>", .func = &cmd_set_admin_user },
        { .command = "admin.pass", .help = "Set admin password: admin.pass <password>", .func = &cmd_set_admin_pass },
        { .command = "led.enable", .help = "Enable/disable status LED: led.enable on|off", .func = &cmd_set_led_enable },
        { .command = "led.gpio", .help = "Set status LED GPIO: led.gpio <gpio>", .func = &cmd_set_led_gpio },
        { .command = "led.brightness", .help = "Set status LED brightness: led.brightness <0-255>", .func = &cmd_set_led_brightness },
        { .command = "led.order", .help = "Set LED color order: led.order rgb|rbg|grb|gbr|brg|bgr", .func = &cmd_set_led_order },
        { .command = "led.test", .help = "Show test color: led.test red|green|blue|yellow|cyan|magenta|white|off", .func = &cmd_led_test },
        { .command = "led.rgb", .help = "Show raw RGB value: led.rgb <r> <g> <b>", .func = &cmd_led_rgb },
        { .command = "ota", .help = "Start HTTPS OTA: ota <https-url>", .func = &cmd_ota },
    };

    for (size_t i = 0; i < sizeof(ro_cmds) / sizeof(ro_cmds[0]); ++i) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&ro_cmds[i]));
    }

    app_mode_t mode = app_boot_mode_get();
    if (mode == APP_MODE_CONFIG || mode == APP_MODE_SAFE) {
        for (size_t i = 0; i < sizeof(cfg_cmds) / sizeof(cfg_cmds[0]); ++i) {
            ESP_ERROR_CHECK(esp_console_cmd_register(&cfg_cmds[i]));
        }
    }
}

static int cmd_help(int argc, char **argv)
{
    app_mode_t mode = app_boot_mode_get();

    printf("Available commands:\n");
    printf("  help                     - List all commands\n");
    printf("  show                     - Show current config\n");
    printf("  ip                       - Show current IP address\n");

    if (mode == APP_MODE_CONFIG || mode == APP_MODE_SAFE) {
        printf("  wifi.ssid <val>          - Set Wi-Fi SSID\n");
        printf("  wifi.pass <val>          - Set Wi-Fi password\n");
        printf("  wifi.mode dhcp|static    - Set IP mode\n");
        printf("  wifi.ip <val>            - Set static IP\n");
        printf("  wifi.mask <val>          - Set netmask\n");
        printf("  wifi.gw <val>            - Set gateway\n");
        printf("  uart1.baud <val>         - Set UART1 baud rate\n");
        printf("  uart2.baud <val>         - Set UART2 baud rate\n");
        printf("  udp.port <1-65535>       - Set UDP management port\n");
        printf("  token <val>              - Set admin token\n");
        printf("  device.name <val>        - Set device name\n");
        printf("  admin.user <val>         - Set admin username\n");
        printf("  admin.pass <val>         - Set admin password\n");
        printf("  led.enable on|off        - Enable or disable status LED\n");
        printf("  led.gpio <gpio>          - Set status LED GPIO\n");
        printf("  led.brightness <0-255>   - Set status LED brightness\n");
        printf("  led.order <order>        - Set LED color order\n");
        printf("  led.test <color>         - Test named LED color\n");
        printf("  led.rgb <r> <g> <b>      - Test raw RGB LED value\n");
        printf("  ota <https-url>          - Download and apply OTA image\n");
        printf("  save                     - Save config to NVS\n");
        printf("  reboot                   - Reboot device\n");
        printf("  factory_reset            - Erase all config and reboot\n");
    } else {
        printf("\n  (Modify commands available in config mode only)\n");
    }

    return 0;
}

static int cmd_ip(int argc, char **argv)
{
    if (app_wifi_is_connected()) {
        char ip[16];
        if (app_wifi_get_ip(ip, sizeof(ip)) == ESP_OK) {
            printf("IP: %s\n", ip);
        } else {
            printf("Failed to get IP\n");
        }
    } else {
        printf("WiFi not connected\n");
    }
    return 0;
}

static int cmd_show(int argc, char **argv)
{
    app_config_t *c = &g_config;
    app_mode_t mode = app_boot_mode_get();
    const char *mode_str = (mode == APP_MODE_CONFIG) ? "CONFIG" :
                           (mode == APP_MODE_SAFE) ? "SAFE" : "NORMAL";

    printf("=== Device Config ===\n");
    printf("  Mode:        %s\n", mode_str);
    printf("  Device Name: %s\n", c->device_name);
    printf("  Token:       %s\n", c->admin_token);
    printf("  Admin User:  %s\n", c->admin_user);
    printf("  Admin Pass:  %s\n", strlen(c->admin_password) > 0 ? "******" : "(empty)");
    printf("  Version:     %s\n", APP_FIRMWARE_VERSION);
    printf("\n=== Wi-Fi ===\n");
    printf("  SSID:        %s\n", c->wifi_ssid);
    printf("  Password:    %s\n", strlen(c->wifi_password) > 0 ? "******" : "(empty)");
    printf("  DHCP:        %s\n", c->wifi_dhcp_enable ? "yes" : "no");
    if (!c->wifi_dhcp_enable) {
        printf("  Static IP:   %s\n", c->wifi_static_ip);
        printf("  Gateway:     %s\n", c->wifi_gateway);
        printf("  Netmask:     %s\n", c->wifi_netmask);
    }
    printf("\n=== UART1 ===\n");
    printf("  Baud:        %d\n", c->uart1_baud);
    printf("  Data Bits:   %d\n", c->uart1_data_bits);
    printf("  Stop Bits:   %d\n", c->uart1_stop_bits);
    printf("  Parity:      %d\n", c->uart1_parity);
    printf("\n=== UART2 ===\n");
    printf("  Baud:        %d\n", c->uart2_baud);
    printf("  Data Bits:   %d\n", c->uart2_data_bits);
    printf("  Stop Bits:   %d\n", c->uart2_stop_bits);
    printf("  Parity:      %d\n", c->uart2_parity);
    printf("\n=== Network ===\n");
    printf("  TCP Port UART1: %d\n", c->tcp_port_uart1);
    printf("  TCP Port UART2: %d\n", c->tcp_port_uart2);
    printf("  UDP Port:       %d\n", c->udp_port);
    printf("  UDP Discovery:  %s\n", c->udp_discovery_enable ? "yes" : "no");
    printf("  Target Ctrl:    %s\n", c->target_ctrl_enable ? "yes" : "no");
    printf("\n=== Status LED ===\n");
    printf("  Enabled:     %s\n", c->status_led_enable ? "yes" : "no");
    printf("  GPIO:        %d\n", c->status_led_gpio);
    printf("  Brightness:  %d\n", c->status_led_brightness);
    printf("  Order:       %s\n", c->status_led_order);
    return 0;
}

static int cmd_save(int argc, char **argv)
{
    esp_err_t err = app_config_save(&g_config);
    if (err == ESP_OK) {
        printf("Config saved OK.\n");
    } else {
        printf("Save FAILED: %s\n", esp_err_to_name(err));
    }
    return 0;
}

static int cmd_reboot(int argc, char **argv)
{
    printf("Rebooting...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return 0;
}

static int cmd_factory_reset(int argc, char **argv)
{
    printf("Factory reset: erasing all config...\n");
    esp_err_t err = app_config_reset();
    if (err != ESP_OK) {
        printf("Factory reset FAILED: %s\n", esp_err_to_name(err));
        return 1;
    }
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return 0;
}

static int require_arg(int argc, const char *cmd_name)
{
    if (argc < 2) {
        printf("Usage: %s <value>\n", cmd_name);
        return -1;
    }
    return 0;
}

static void join_args(int argc, char **argv, char *buf, size_t buf_len)
{
    buf[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        if (i > 1) {
            strlcat(buf, " ", buf_len);
        }
        strlcat(buf, argv[i], buf_len);
    }
}

static int parse_on_off(const char *value, bool *result)
{
    if (!value || !result) {
        return -1;
    }

    if (strcmp(value, "on") == 0 || strcmp(value, "1") == 0 || strcmp(value, "true") == 0) {
        *result = true;
        return 0;
    }
    if (strcmp(value, "off") == 0 || strcmp(value, "0") == 0 || strcmp(value, "false") == 0) {
        *result = false;
        return 0;
    }

    return -1;
}

static int parse_int_arg(const char *value, int *result)
{
    char *end = NULL;
    long parsed;

    if (!value || !result) {
        return -1;
    }

    parsed = strtol(value, &end, 10);
    if ((end == value) || (end && *end != '\0')) {
        return -1;
    }

    *result = (int)parsed;
    return 0;
}

static int normalize_led_order_arg(const char *src, char *dst, size_t len)
{
    char a;
    char b;
    char c;

    if (!src || !dst || len < 4 || strlen(src) != 3) {
        return -1;
    }

    a = (char)toupper((unsigned char)src[0]);
    b = (char)toupper((unsigned char)src[1]);
    c = (char)toupper((unsigned char)src[2]);

    if ((a != 'R' && a != 'G' && a != 'B') ||
        (b != 'R' && b != 'G' && b != 'B') ||
        (c != 'R' && c != 'G' && c != 'B') ||
        a == b || a == c || b == c) {
        return -1;
    }

    dst[0] = a;
    dst[1] = b;
    dst[2] = c;
    dst[3] = '\0';
    return 0;
}

static int cmd_set_wifi_ssid(int argc, char **argv)
{
    if (require_arg(argc, "wifi.ssid") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.wifi_ssid, sizeof(g_config.wifi_ssid));
    printf("wifi.ssid = %s\n", g_config.wifi_ssid);
    return 0;
}

static int cmd_set_wifi_pass(int argc, char **argv)
{
    if (require_arg(argc, "wifi.pass") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.wifi_password, sizeof(g_config.wifi_password));
    printf("wifi.password set.\n");
    return 0;
}

static int cmd_set_wifi_mode(int argc, char **argv)
{
    if (require_arg(argc, "wifi.mode") < 0) {
        return 1;
    }
    if (strcmp(argv[1], "dhcp") == 0) {
        g_config.wifi_dhcp_enable = true;
        printf("wifi.mode = dhcp\n");
    } else if (strcmp(argv[1], "static") == 0) {
        g_config.wifi_dhcp_enable = false;
        printf("wifi.mode = static\n");
    } else {
        printf("Unknown mode. Use 'dhcp' or 'static'.\n");
        return 1;
    }
    return 0;
}

static int cmd_set_wifi_ip(int argc, char **argv)
{
    if (require_arg(argc, "wifi.ip") < 0) {
        return 1;
    }
    strlcpy(g_config.wifi_static_ip, argv[1], sizeof(g_config.wifi_static_ip));
    printf("wifi.ip = %s\n", g_config.wifi_static_ip);
    return 0;
}

static int cmd_set_wifi_mask(int argc, char **argv)
{
    if (require_arg(argc, "wifi.mask") < 0) {
        return 1;
    }
    strlcpy(g_config.wifi_netmask, argv[1], sizeof(g_config.wifi_netmask));
    printf("wifi.mask = %s\n", g_config.wifi_netmask);
    return 0;
}

static int cmd_set_wifi_gw(int argc, char **argv)
{
    if (require_arg(argc, "wifi.gw") < 0) {
        return 1;
    }
    strlcpy(g_config.wifi_gateway, argv[1], sizeof(g_config.wifi_gateway));
    printf("wifi.gw = %s\n", g_config.wifi_gateway);
    return 0;
}

static int cmd_set_uart1_baud(int argc, char **argv)
{
    if (require_arg(argc, "uart1.baud") < 0) {
        return 1;
    }
    g_config.uart1_baud = atoi(argv[1]);
    printf("uart1.baud = %d\n", g_config.uart1_baud);
    return 0;
}

static int cmd_set_uart2_baud(int argc, char **argv)
{
    if (require_arg(argc, "uart2.baud") < 0) {
        return 1;
    }
    g_config.uart2_baud = atoi(argv[1]);
    printf("uart2.baud = %d\n", g_config.uart2_baud);
    return 0;
}

static int cmd_set_udp_port(int argc, char **argv)
{
    int udp_port = 0;

    if (require_arg(argc, "udp.port") < 0) {
        return 1;
    }

    if (parse_int_arg(argv[1], &udp_port) < 0 || udp_port < 1 || udp_port > 65535) {
        printf("Usage: udp.port <1-65535>\n");
        return 1;
    }

    g_config.udp_port = udp_port;
    printf("udp_port = %d\n", g_config.udp_port);
    printf("Note: run 'save' to persist. New port applies after reboot or UDP service restart.\n");
    return 0;
}

static int cmd_set_token(int argc, char **argv)
{
    if (require_arg(argc, "token") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.admin_token, sizeof(g_config.admin_token));
    printf("admin_token set.\n");
    return 0;
}

static int cmd_set_admin_user(int argc, char **argv)
{
    if (require_arg(argc, "admin.user") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.admin_user, sizeof(g_config.admin_user));
    printf("admin_user = %s\n", g_config.admin_user);
    return 0;
}

static int cmd_set_admin_pass(int argc, char **argv)
{
    if (require_arg(argc, "admin.pass") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.admin_password, sizeof(g_config.admin_password));
    printf("admin_password set.\n");
    return 0;
}

static int cmd_set_device_name(int argc, char **argv)
{
    if (require_arg(argc, "device.name") < 0) {
        return 1;
    }
    join_args(argc, argv, g_config.device_name, sizeof(g_config.device_name));
    printf("device.name = %s\n", g_config.device_name);
    return 0;
}

static int cmd_set_led_enable(int argc, char **argv)
{
    bool enable = false;
    bool previous = g_config.status_led_enable;
    esp_err_t err;

    if (require_arg(argc, "led.enable") < 0) {
        return 1;
    }
    if (parse_on_off(argv[1], &enable) < 0) {
        printf("Usage: led.enable on|off\n");
        return 1;
    }

    g_config.status_led_enable = enable;
    err = app_status_led_reconfigure();
    if (err != ESP_OK) {
        g_config.status_led_enable = previous;
        (void)app_status_led_reconfigure();
        printf("Failed to apply status LED setting: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("status_led_enable = %s\n", enable ? "on" : "off");
    return 0;
}

static int cmd_set_led_gpio(int argc, char **argv)
{
    int gpio_num = 0;
    int previous = g_config.status_led_gpio;
    esp_err_t err;

    if (require_arg(argc, "led.gpio") < 0) {
        return 1;
    }
    if (parse_int_arg(argv[1], &gpio_num) < 0 || !GPIO_IS_VALID_OUTPUT_GPIO(gpio_num)) {
        printf("Invalid GPIO. Use a valid output-capable pin.\n");
        return 1;
    }

    g_config.status_led_gpio = gpio_num;
    err = app_status_led_reconfigure();
    if (err != ESP_OK) {
        g_config.status_led_gpio = previous;
        (void)app_status_led_reconfigure();
        printf("Failed to apply LED GPIO: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("status_led_gpio = %d\n", g_config.status_led_gpio);
    return 0;
}

static int cmd_set_led_brightness(int argc, char **argv)
{
    int brightness = 0;
    int previous = g_config.status_led_brightness;
    esp_err_t err;

    if (require_arg(argc, "led.brightness") < 0) {
        return 1;
    }
    if (parse_int_arg(argv[1], &brightness) < 0 || brightness < 0 || brightness > 255) {
        printf("Brightness must be 0-255.\n");
        return 1;
    }

    g_config.status_led_brightness = brightness;
    err = app_status_led_reconfigure();
    if (err != ESP_OK) {
        g_config.status_led_brightness = previous;
        (void)app_status_led_reconfigure();
        printf("Failed to apply LED brightness: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("status_led_brightness = %d\n", g_config.status_led_brightness);
    return 0;
}

static int cmd_set_led_order(int argc, char **argv)
{
    char normalized[4];
    char previous[sizeof(g_config.status_led_order)];
    esp_err_t err;

    if (require_arg(argc, "led.order") < 0) {
        return 1;
    }

    if (normalize_led_order_arg(argv[1], normalized, sizeof(normalized)) < 0) {
        printf("Usage: led.order rgb|rbg|grb|gbr|brg|bgr\n");
        return 1;
    }

    strlcpy(previous, g_config.status_led_order, sizeof(previous));
    strlcpy(g_config.status_led_order, normalized, sizeof(g_config.status_led_order));
    err = app_status_led_reconfigure();
    if (err != ESP_OK) {
        strlcpy(g_config.status_led_order, previous, sizeof(g_config.status_led_order));
        (void)app_status_led_reconfigure();
        printf("Failed to apply LED order: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("status_led_order = %s\n", g_config.status_led_order);
    return 0;
}

static int cmd_led_test(int argc, char **argv)
{
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    esp_err_t err;

    if (require_arg(argc, "led.test") < 0) {
        return 1;
    }

    if (strcmp(argv[1], "red") == 0) {
        red = 255;
    } else if (strcmp(argv[1], "green") == 0) {
        green = 255;
    } else if (strcmp(argv[1], "blue") == 0) {
        blue = 255;
    } else if (strcmp(argv[1], "yellow") == 0) {
        red = 255;
        green = 255;
    } else if (strcmp(argv[1], "cyan") == 0) {
        green = 255;
        blue = 255;
    } else if (strcmp(argv[1], "magenta") == 0) {
        red = 255;
        blue = 255;
    } else if (strcmp(argv[1], "white") == 0) {
        red = 255;
        green = 255;
        blue = 255;
    } else if (strcmp(argv[1], "off") == 0) {
        red = 0;
        green = 0;
        blue = 0;
    } else {
        printf("Usage: led.test red|green|blue|yellow|cyan|magenta|white|off\n");
        return 1;
    }

    err = app_status_led_set_rgb(red, green, blue);
    if (err != ESP_OK) {
        printf("LED test FAILED: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("LED test color applied: %s\n", argv[1]);
    return 0;
}

static int cmd_led_rgb(int argc, char **argv)
{
    int red = 0;
    int green = 0;
    int blue = 0;
    esp_err_t err;

    if (argc != 4) {
        printf("Usage: led.rgb <r> <g> <b>\n");
        return 1;
    }

    if (parse_int_arg(argv[1], &red) < 0 ||
        parse_int_arg(argv[2], &green) < 0 ||
        parse_int_arg(argv[3], &blue) < 0 ||
        red < 0 || red > 255 ||
        green < 0 || green > 255 ||
        blue < 0 || blue > 255) {
        printf("RGB values must be 0-255.\n");
        return 1;
    }

    err = app_status_led_set_rgb((uint8_t)red, (uint8_t)green, (uint8_t)blue);
    if (err != ESP_OK) {
        printf("LED RGB FAILED: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("LED raw rgb applied: R=%d G=%d B=%d\n", red, green, blue);
    return 0;
}

static int cmd_ota(int argc, char **argv)
{
    char url[256];
    esp_err_t err;

    if (require_arg(argc, "ota") < 0) {
        return 1;
    }

    join_args(argc, argv, url, sizeof(url));
    err = app_ota_start(url);
    if (err != ESP_OK) {
        printf("OTA FAILED: %s\n", esp_err_to_name(err));
        return 1;
    }

    printf("OTA success. Rebooting into new firmware...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
    return 0;
}

static void cli_task(void *arg)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_cfg.prompt = "cloud_uart>";
    repl_cfg.max_cmdline_length = 256;

    esp_console_dev_uart_config_t uart_cfg = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&uart_cfg, &repl_cfg, &repl));

    register_commands();
    ESP_ERROR_CHECK(esp_console_start_repl(repl));

    ESP_LOGI(TAG, "CLI task started");
    vTaskDelete(NULL);
}

esp_err_t app_cli_init(void)
{
    linenoiseSetDumbMode(1);
    return ESP_OK;
}

void app_cli_start(void)
{
    if (xTaskCreate(cli_task, "cli_task", CLI_TASK_STACK_SIZE, NULL, CLI_TASK_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create CLI task");
    }
}
