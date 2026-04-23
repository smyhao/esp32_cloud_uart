#include "app_udp_discovery.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "app_main.h"
#include "app_ota.h"
#include "app_status_led.h"
#include "app_wifi.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "app_udp";
static volatile bool s_running = false;
static TaskHandle_t s_task_handle = NULL;
static int s_sock = -1;

#define UDP_PORT_MIN 1
#define UDP_PORT_MAX 65535

/* ── Discovery protocol (existing) ─────────────────────────────────── */

#define UDP_DISCOVERY_MAGIC  "CLOUD_UART_DISCOVER"
#define UDP_RESPONSE_MAGIC   "CLOUD_UART_RESPONSE"

/* ── Management protocol ───────────────────────────────────────────── */

#define UDP_AUTH_MAGIC          "CLOUD_UART_AUTH"
#define UDP_AUTH_OK_MAGIC       "CLOUD_UART_AUTH_OK"
#define UDP_AUTH_FAIL_MAGIC     "CLOUD_UART_AUTH_FAIL"
#define UDP_CONFIG_GET_MAGIC    "CLOUD_UART_CONFIG_GET"
#define UDP_CONFIG_SET_MAGIC    "CLOUD_UART_CONFIG_SET"
#define UDP_OTA_MAGIC           "CLOUD_UART_OTA"
#define UDP_OTA_STARTING_MAGIC  "CLOUD_UART_OTA_STARTING"
#define UDP_SAVE_MAGIC          "CLOUD_UART_SAVE"
#define UDP_REBOOT_MAGIC        "CLOUD_UART_REBOOT"
#define UDP_OK_MAGIC            "CLOUD_UART_OK"
#define UDP_FAIL_MAGIC          "CLOUD_UART_FAIL"

/* ── Session management ────────────────────────────────────────────── */

#define SESSION_TOKEN_LEN  16
#define SESSION_TIMEOUT_MS (5 * 60 * 1000)

static char s_session_token[SESSION_TOKEN_LEN * 2 + 1];
static int64_t s_session_timestamp = 0;

typedef struct {
    bool led_changed;
    bool udp_port_changed;
} config_apply_effects_t;

/* ── Parameter parsing helpers ─────────────────────────────────────── */

static const char *find_param(const char *str, const char *key, int *out_len)
{
    char search[64];
    int search_len = snprintf(search, sizeof(search), "%s=", key);

    const char *p = str;
    while (*p) {
        if (p != str) {
            if (*p == '|') {
                p++;
            } else {
                p++;
                continue;
            }
        }
        if (strncmp(p, search, search_len) == 0) {
            const char *val_start = p + search_len;
            const char *val_end = val_start;
            while (*val_end && *val_end != '|') {
                val_end++;
            }
            *out_len = (int)(val_end - val_start);
            return val_start;
        }
        while (*p && *p != '|') {
            p++;
        }
    }
    return NULL;
}

static bool copy_param(const char *str, const char *key, char *buf, size_t buf_len)
{
    int len = 0;
    const char *val = find_param(str, key, &len);
    if (!val || len <= 0) {
        return false;
    }
    size_t copy_len = (size_t)len;
    if (copy_len >= buf_len) {
        copy_len = buf_len - 1;
    }
    memcpy(buf, val, copy_len);
    buf[copy_len] = '\0';
    return true;
}

static bool str_ieq(const char *a, const char *b)
{
    if (!a || !b) {
        return false;
    }
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static bool parse_bool_value(const char *value)
{
    return (strcmp(value, "1") == 0) ||
           str_ieq(value, "true") ||
           str_ieq(value, "yes") ||
           str_ieq(value, "on");
}

static bool parse_bool_arg(const char *value, bool *out)
{
    if (!value || !out) {
        return false;
    }
    if (parse_bool_value(value)) {
        *out = true;
        return true;
    }
    if (strcmp(value, "0") == 0 || str_ieq(value, "false") ||
        str_ieq(value, "no") || str_ieq(value, "off")) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int_value(const char *value, int *out)
{
    char *end = NULL;
    long parsed = 0;

    if (!value || !out || value[0] == '\0') {
        return false;
    }

    errno = 0;
    parsed = strtol(value, &end, 10);
    if (errno != 0 || end == value || (end && *end != '\0') ||
        parsed < INT_MIN || parsed > INT_MAX) {
        return false;
    }

    *out = (int)parsed;
    return true;
}

static bool normalize_led_order_value(const char *src, char *dst, size_t len)
{
    char a;
    char b;
    char c;

    if (!src || !dst || len < 4 || strlen(src) != 3) {
        return false;
    }

    a = (char)toupper((unsigned char)src[0]);
    b = (char)toupper((unsigned char)src[1]);
    c = (char)toupper((unsigned char)src[2]);

    if ((a != 'R' && a != 'G' && a != 'B') ||
        (b != 'R' && b != 'G' && b != 'B') ||
        (c != 'R' && c != 'G' && c != 'B') ||
        a == b || a == c || b == c) {
        return false;
    }

    dst[0] = a;
    dst[1] = b;
    dst[2] = c;
    dst[3] = '\0';
    return true;
}

/* ── Session helpers ───────────────────────────────────────────────── */

static int64_t uptime_ms(void)
{
    return (int64_t)xTaskGetTickCount() * (1000 / configTICK_RATE_HZ);
}

static void generate_session_token(void)
{
    uint8_t raw[SESSION_TOKEN_LEN];
    esp_fill_random(raw, sizeof(raw));
    for (int i = 0; i < SESSION_TOKEN_LEN; i++) {
        snprintf(&s_session_token[i * 2], 3, "%02x", raw[i]);
    }
    s_session_timestamp = uptime_ms();
}

static bool is_session_valid(const char *str)
{
    if (s_session_token[0] == '\0' || (uptime_ms() - s_session_timestamp) > SESSION_TIMEOUT_MS) {
        s_session_token[0] = '\0';
        return false;
    }

    char token[SESSION_TOKEN_LEN * 2 + 1];
    if (!copy_param(str, "token", token, sizeof(token))) {
        return false;
    }
    return strcmp(token, s_session_token) == 0;
}

static void refresh_session(void)
{
    s_session_timestamp = uptime_ms();
}

/* ── Response helper ───────────────────────────────────────────────── */

static void send_resp(int sock, const char *resp, int len,
                      struct sockaddr_in *dst, socklen_t dst_len)
{
    sendto(sock, resp, len, 0, (struct sockaddr *)dst, dst_len);
}

static void send_simple(int sock, const char *magic,
                        struct sockaddr_in *dst, socklen_t dst_len)
{
    send_resp(sock, magic, strlen(magic), dst, dst_len);
}

static int create_bound_socket(int udp_port)
{
    int sock;
    int broadcast = 1;
    struct timeval recv_timeout = { .tv_sec = 0, .tv_usec = 500000 };
    struct sockaddr_in bind_addr;

    if (udp_port < UDP_PORT_MIN || udp_port > UDP_PORT_MAX) {
        ESP_LOGE(TAG, "Invalid UDP port: %d", udp_port);
        return -1;
    }

    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() failed: errno %d", errno);
        return -1;
    }

    if (setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) != 0) {
        ESP_LOGW(TAG, "setsockopt(SO_BROADCAST) failed: errno %d", errno);
    }
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &recv_timeout, sizeof(recv_timeout)) != 0) {
        ESP_LOGW(TAG, "setsockopt(SO_RCVTIMEO) failed: errno %d", errno);
    }

    memset(&bind_addr, 0, sizeof(bind_addr));
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_port = htons(udp_port);
    bind_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) != 0) {
        ESP_LOGE(TAG, "bind() failed on port %d: errno %d", udp_port, errno);
        close(sock);
        return -1;
    }

    ESP_LOGI(TAG, "UDP listening on port %d (discovery + management)", udp_port);
    return sock;
}

/* ── Handler: AUTH ──────────────────────────────────────────────────── */

static void handle_auth(int sock, const char *buf,
                        struct sockaddr_in *src, socklen_t addr_len)
{
    char user[32];
    char pass[32];

    if (!copy_param(buf, "user", user, sizeof(user)) ||
        !copy_param(buf, "pass", pass, sizeof(pass))) {
        send_simple(sock, UDP_AUTH_FAIL_MAGIC, src, addr_len);
        return;
    }

    if (strcmp(user, g_config.admin_user) != 0 ||
        strcmp(pass, g_config.admin_password) != 0) {
        ESP_LOGW(TAG, "Auth failed for user '%s'", user);
        send_simple(sock, UDP_AUTH_FAIL_MAGIC, src, addr_len);
        return;
    }

    generate_session_token();
    char resp[128];
    int len = snprintf(resp, sizeof(resp), "%s|token=%s",
                       UDP_AUTH_OK_MAGIC, s_session_token);
    send_resp(sock, resp, len, src, addr_len);
    ESP_LOGI(TAG, "Auth OK for user '%s'", user);
}

/* ── Handler: CONFIG_GET ────────────────────────────────────────────── */

static void handle_config_get(int sock, const char *buf,
                              struct sockaddr_in *src, socklen_t addr_len)
{
    if (!is_session_valid(buf)) {
        send_simple(sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }
    refresh_session();

    char resp[1536];
    int len = snprintf(resp, sizeof(resp),
        "%s"
        "|wifi_ssid=%s|wifi_password=%s|wifi_dhcp_enable=%s|wifi_static_ip=%s|wifi_gateway=%s|wifi_netmask=%s"
        "|device_name=%s|admin_token=%s|admin_user=%s|admin_password=%s"
        "|uart1_baud=%d|uart1_data_bits=%d|uart1_stop_bits=%d|uart1_parity=%d"
        "|uart2_baud=%d|uart2_data_bits=%d|uart2_stop_bits=%d|uart2_parity=%d"
        "|tcp_port_uart1=%d|tcp_port_uart2=%d|udp_port=%d|udp_discovery_enable=%s|target_ctrl_enable=%s"
        "|status_led_enable=%s|status_led_gpio=%d|status_led_brightness=%d|status_led_order=%s",
        UDP_OK_MAGIC,
        g_config.wifi_ssid,
        g_config.wifi_password,
        g_config.wifi_dhcp_enable ? "1" : "0",
        g_config.wifi_static_ip,
        g_config.wifi_gateway,
        g_config.wifi_netmask,
        g_config.device_name,
        g_config.admin_token,
        g_config.admin_user,
        g_config.admin_password,
        g_config.uart1_baud,
        g_config.uart1_data_bits,
        g_config.uart1_stop_bits,
        g_config.uart1_parity,
        g_config.uart2_baud,
        g_config.uart2_data_bits,
        g_config.uart2_stop_bits,
        g_config.uart2_parity,
        g_config.tcp_port_uart1,
        g_config.tcp_port_uart2,
        g_config.udp_port,
        g_config.udp_discovery_enable ? "1" : "0",
        g_config.target_ctrl_enable ? "1" : "0",
        g_config.status_led_enable ? "1" : "0",
        g_config.status_led_gpio,
        g_config.status_led_brightness,
        g_config.status_led_order);

    send_resp(sock, resp, len, src, addr_len);
}

/* ── Config key-value apply ────────────────────────────────────────── */

static esp_err_t apply_config_kv(const char *key, const char *value,
                                 config_apply_effects_t *effects,
                                 char *error_text, size_t error_text_len)
{
    int parsed = 0;
    bool bool_value = false;
    char normalized_order[4];

    if (!key || !value || !effects) {
        return ESP_ERR_INVALID_ARG;
    }

    if (error_text && error_text_len > 0) {
        error_text[0] = '\0';
    }

    if (strcmp(key, "wifi_ssid") == 0) {
        strlcpy(g_config.wifi_ssid, value, sizeof(g_config.wifi_ssid));
    } else if (strcmp(key, "wifi_password") == 0) {
        strlcpy(g_config.wifi_password, value, sizeof(g_config.wifi_password));
    } else if (strcmp(key, "wifi_dhcp_enable") == 0 || strcmp(key, "wifi_dhcp") == 0 || strcmp(key, "dhcp") == 0) {
        if (!parse_bool_arg(value, &bool_value)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_bool:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.wifi_dhcp_enable = bool_value;
    } else if (strcmp(key, "wifi_static_ip") == 0 || strcmp(key, "wifi_ip") == 0 || strcmp(key, "ip") == 0) {
        strlcpy(g_config.wifi_static_ip, value, sizeof(g_config.wifi_static_ip));
    } else if (strcmp(key, "wifi_gateway") == 0 || strcmp(key, "wifi_gw") == 0 || strcmp(key, "gw") == 0) {
        strlcpy(g_config.wifi_gateway, value, sizeof(g_config.wifi_gateway));
    } else if (strcmp(key, "wifi_netmask") == 0 || strcmp(key, "wifi_mask") == 0 || strcmp(key, "mask") == 0) {
        strlcpy(g_config.wifi_netmask, value, sizeof(g_config.wifi_netmask));
    } else if (strcmp(key, "device_name") == 0) {
        strlcpy(g_config.device_name, value, sizeof(g_config.device_name));
    } else if (strcmp(key, "admin_token") == 0) {
        strlcpy(g_config.admin_token, value, sizeof(g_config.admin_token));
    } else if (strcmp(key, "admin_user") == 0) {
        strlcpy(g_config.admin_user, value, sizeof(g_config.admin_user));
    } else if (strcmp(key, "admin_password") == 0) {
        strlcpy(g_config.admin_password, value, sizeof(g_config.admin_password));
    } else if (strcmp(key, "uart1_baud") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart1_baud = parsed;
    } else if (strcmp(key, "uart1_data_bits") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart1_data_bits = parsed;
    } else if (strcmp(key, "uart1_stop_bits") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart1_stop_bits = parsed;
    } else if (strcmp(key, "uart1_parity") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart1_parity = parsed;
    } else if (strcmp(key, "uart2_baud") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart2_baud = parsed;
    } else if (strcmp(key, "uart2_data_bits") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart2_data_bits = parsed;
    } else if (strcmp(key, "uart2_stop_bits") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart2_stop_bits = parsed;
    } else if (strcmp(key, "uart2_parity") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.uart2_parity = parsed;
    } else if (strcmp(key, "tcp_port_uart1") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.tcp_port_uart1 = parsed;
    } else if (strcmp(key, "tcp1") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.tcp_port_uart1 = parsed;
    } else if (strcmp(key, "tcp_port_uart2") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.tcp_port_uart2 = parsed;
    } else if (strcmp(key, "tcp2") == 0) {
        if (!parse_int_value(value, &parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_int:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.tcp_port_uart2 = parsed;
    } else if (strcmp(key, "udp_port") == 0 || strcmp(key, "udp") == 0) {
        if (!parse_int_value(value, &parsed) || parsed < UDP_PORT_MIN || parsed > UDP_PORT_MAX) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_udp_port:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        if (g_config.udp_port != parsed) {
            g_config.udp_port = parsed;
            effects->udp_port_changed = true;
        }
    } else if (strcmp(key, "udp_discovery_enable") == 0 || strcmp(key, "udp_disc") == 0) {
        if (!parse_bool_arg(value, &bool_value)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_bool:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.udp_discovery_enable = bool_value;
    } else if (strcmp(key, "target_ctrl_enable") == 0 || strcmp(key, "target_ctrl") == 0) {
        if (!parse_bool_arg(value, &bool_value)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_bool:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        g_config.target_ctrl_enable = bool_value;
    } else if (strcmp(key, "status_led_enable") == 0 || strcmp(key, "led_enable") == 0) {
        if (!parse_bool_arg(value, &bool_value)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_bool:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        if (g_config.status_led_enable != bool_value) {
            g_config.status_led_enable = bool_value;
            effects->led_changed = true;
        }
    } else if (strcmp(key, "status_led_gpio") == 0 || strcmp(key, "led_gpio") == 0) {
        if (!parse_int_value(value, &parsed) || !GPIO_IS_VALID_OUTPUT_GPIO(parsed)) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_led_gpio:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        if (g_config.status_led_gpio != parsed) {
            g_config.status_led_gpio = parsed;
            effects->led_changed = true;
        }
    } else if (strcmp(key, "status_led_brightness") == 0 || strcmp(key, "led_brightness") == 0) {
        if (!parse_int_value(value, &parsed) || parsed < 0 || parsed > 255) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_led_brightness:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        if (g_config.status_led_brightness != parsed) {
            g_config.status_led_brightness = parsed;
            effects->led_changed = true;
        }
    } else if (strcmp(key, "status_led_order") == 0 || strcmp(key, "led_order") == 0) {
        if (!normalize_led_order_value(value, normalized_order, sizeof(normalized_order))) {
            if (error_text && error_text_len > 0) {
                snprintf(error_text, error_text_len, "invalid_led_order:%s", value);
            }
            return ESP_ERR_INVALID_ARG;
        }
        if (strcmp(g_config.status_led_order, normalized_order) != 0) {
            strlcpy(g_config.status_led_order, normalized_order, sizeof(g_config.status_led_order));
            effects->led_changed = true;
        }
    } else {
        if (error_text && error_text_len > 0) {
            snprintf(error_text, error_text_len, "unknown_key:%s", key);
        }
        return ESP_ERR_INVALID_ARG;
    }
    return ESP_OK;
}

/* ── Handler: CONFIG_SET ────────────────────────────────────────────── */

static void handle_config_set(int *sock, const char *buf,
                              struct sockaddr_in *src, socklen_t addr_len)
{
    int new_sock = -1;
    app_config_t previous;
    config_apply_effects_t effects = { 0 };
    char error_text[96];

    if (!sock || *sock < 0) {
        return;
    }

    if (!is_session_valid(buf)) {
        send_simple(*sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }
    refresh_session();

    char key[64];
    char value[128];
    if (!copy_param(buf, "key", key, sizeof(key)) ||
        !copy_param(buf, "value", value, sizeof(value))) {
        send_simple(*sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }

    previous = g_config;
    esp_err_t err = apply_config_kv(key, value, &effects, error_text, sizeof(error_text));
    if (err != ESP_OK) {
        char resp[128];
        const char *reason = (error_text[0] != '\0') ? error_text : esp_err_to_name(err);
        int len = snprintf(resp, sizeof(resp), "%s|error=%s",
                           UDP_FAIL_MAGIC, reason);
        send_resp(*sock, resp, len, src, addr_len);
        return;
    }

    if (effects.led_changed) {
        err = app_status_led_reconfigure();
        if (err != ESP_OK) {
            g_config = previous;
            (void)app_status_led_reconfigure();

            char resp[128];
            int len = snprintf(resp, sizeof(resp), "%s|error=led_reconfigure_failed:%s",
                               UDP_FAIL_MAGIC, esp_err_to_name(err));
            send_resp(*sock, resp, len, src, addr_len);
            return;
        }
    }

    if (effects.udp_port_changed) {
        new_sock = create_bound_socket(g_config.udp_port);
        if (new_sock < 0) {
            g_config = previous;
            char resp[128];
            int len = snprintf(resp, sizeof(resp), "%s|error=udp_rebind_failed:%d",
                               UDP_FAIL_MAGIC, previous.udp_port);
            send_resp(*sock, resp, len, src, addr_len);
            return;
        }

        send_simple(*sock, UDP_OK_MAGIC, src, addr_len);
        ESP_LOGI(TAG, "Config set: %s", key);

        int old_sock = *sock;
        *sock = new_sock;
        s_sock = new_sock;
        close(old_sock);
        ESP_LOGI(TAG, "UDP management switched to port %d", g_config.udp_port);
        return;
    }

    send_simple(*sock, UDP_OK_MAGIC, src, addr_len);
    ESP_LOGI(TAG, "Config set: %s", key);
}

/* ── Handler: OTA (async) ──────────────────────────────────────────── */

static void ota_async_task(void *arg)
{
    char *url = (char *)arg;
    ESP_LOGI(TAG, "Starting async OTA: %s", url);
    app_status_led_set(APP_LED_STATUS_OTA_IN_PROGRESS);

    esp_err_t err = app_ota_start(url);
    free(url);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "OTA success, rebooting...");
        app_status_led_set(APP_LED_STATUS_OTA_SUCCESS);
        vTaskDelay(pdMS_TO_TICKS(800));
        esp_restart();
    } else {
        ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(err));
        app_status_led_set(app_wifi_is_connected()
            ? APP_LED_STATUS_WIFI_CONNECTED
            : APP_LED_STATUS_WIFI_DISCONNECTED);
    }
    vTaskDelete(NULL);
}

static void handle_ota(int sock, const char *buf,
                       struct sockaddr_in *src, socklen_t addr_len)
{
    if (!is_session_valid(buf)) {
        send_simple(sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }

    char url[256];
    if (!copy_param(buf, "url", url, sizeof(url))) {
        send_simple(sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }

    send_simple(sock, UDP_OTA_STARTING_MAGIC, src, addr_len);

    char *url_copy = strdup(url);
    if (!url_copy) {
        ESP_LOGE(TAG, "Out of memory for OTA URL");
        return;
    }

    if (xTaskCreate(ota_async_task, "ota_async", 8192, url_copy, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create OTA task");
        free(url_copy);
    }
}

/* ── Handler: SAVE ──────────────────────────────────────────────────── */

static void handle_save(int sock, const char *buf,
                        struct sockaddr_in *src, socklen_t addr_len)
{
    if (!is_session_valid(buf)) {
        send_simple(sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }

    esp_err_t err = app_config_save(&g_config);
    if (err == ESP_OK) {
        send_simple(sock, UDP_OK_MAGIC, src, addr_len);
        ESP_LOGI(TAG, "Config saved via UDP");
    } else {
        char resp[80];
        int len = snprintf(resp, sizeof(resp), "%s|error=%s",
                           UDP_FAIL_MAGIC, esp_err_to_name(err));
        send_resp(sock, resp, len, src, addr_len);
    }
}

/* ── Handler: REBOOT ───────────────────────────────────────────────── */

static void handle_reboot(int sock, const char *buf,
                          struct sockaddr_in *src, socklen_t addr_len)
{
    if (!is_session_valid(buf)) {
        send_simple(sock, UDP_FAIL_MAGIC, src, addr_len);
        return;
    }

    send_simple(sock, UDP_OK_MAGIC, src, addr_len);
    ESP_LOGI(TAG, "Reboot requested via UDP");
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_restart();
}

/* ── UDP task ──────────────────────────────────────────────────────── */

static void udp_task(void *arg)
{
    int sock = create_bound_socket(g_config.udp_port);
    if (sock < 0) {
        s_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    s_sock = sock;

    uint8_t buf[512];
    while (s_running) {
        struct sockaddr_in src_addr;
        socklen_t addr_len = sizeof(src_addr);
        int len = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                           (struct sockaddr *)&src_addr, &addr_len);
        if (len < 0) {
            if (!s_running) break;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            ESP_LOGW(TAG, "recvfrom() error: errno %d", errno);
            continue;
        }

        buf[len] = '\0';

        /* Discovery protocol — unchanged */
        if (strncmp((char *)buf, UDP_DISCOVERY_MAGIC, strlen(UDP_DISCOVERY_MAGIC)) == 0) {
            ESP_LOGI(TAG, "Discovery request from %s:%d",
                     inet_ntoa(src_addr.sin_addr), ntohs(src_addr.sin_port));

            char ip[16] = "0.0.0.0";
            app_wifi_get_ip(ip, sizeof(ip));

            char resp[256];
            int resp_len = snprintf(resp, sizeof(resp),
                "%s|name=%s|ip=%s|ver=%s|tcp1=%d|tcp2=%d|udp=%d|online=%s",
                UDP_RESPONSE_MAGIC,
                g_config.device_name, ip, APP_FIRMWARE_VERSION,
                g_config.tcp_port_uart1, g_config.tcp_port_uart2,
                g_config.udp_port,
                app_wifi_is_connected() ? "1" : "0");

            sendto(sock, resp, resp_len, 0, (struct sockaddr *)&src_addr, addr_len);
            continue;
        }

        /* Management protocol dispatch */
        if (strncmp((char *)buf, UDP_AUTH_MAGIC "|",
                    strlen(UDP_AUTH_MAGIC) + 1) == 0) {
            handle_auth(sock, (char *)buf, &src_addr, addr_len);
        } else if (strncmp((char *)buf, UDP_CONFIG_GET_MAGIC "|",
                           strlen(UDP_CONFIG_GET_MAGIC) + 1) == 0) {
            handle_config_get(sock, (char *)buf, &src_addr, addr_len);
        } else if (strncmp((char *)buf, UDP_CONFIG_SET_MAGIC "|",
                           strlen(UDP_CONFIG_SET_MAGIC) + 1) == 0) {
            handle_config_set(&sock, (char *)buf, &src_addr, addr_len);
        } else if (strncmp((char *)buf, UDP_OTA_MAGIC "|",
                           strlen(UDP_OTA_MAGIC) + 1) == 0) {
            handle_ota(sock, (char *)buf, &src_addr, addr_len);
        } else if (strncmp((char *)buf, UDP_SAVE_MAGIC "|",
                           strlen(UDP_SAVE_MAGIC) + 1) == 0) {
            handle_save(sock, (char *)buf, &src_addr, addr_len);
        } else if (strncmp((char *)buf, UDP_REBOOT_MAGIC "|",
                           strlen(UDP_REBOOT_MAGIC) + 1) == 0) {
            handle_reboot(sock, (char *)buf, &src_addr, addr_len);
        }
    }

    close(sock);
    s_sock = -1;
    s_task_handle = NULL;
    ESP_LOGI(TAG, "UDP task exiting");
    vTaskDelete(NULL);
}

/* ── Public API ────────────────────────────────────────────────────── */

esp_err_t app_udp_discovery_init(void)
{
    return ESP_OK;
}

void app_udp_discovery_start(void)
{
    if (s_running) {
        return;
    }

    if (!g_config.udp_discovery_enable) {
        ESP_LOGI(TAG, "UDP discovery disabled");
        return;
    }

    s_running = true;
    if (xTaskCreate(udp_task, "udp_disc", UDP_TASK_STACK_SIZE,
                    NULL, UDP_TASK_PRIORITY, &s_task_handle) != pdPASS) {
        s_running = false;
        s_task_handle = NULL;
        ESP_LOGE(TAG, "Failed to create UDP task");
    }
}

void app_udp_discovery_stop(void)
{
    s_running = false;
    for (int i = 0; i < 10 && s_task_handle; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
