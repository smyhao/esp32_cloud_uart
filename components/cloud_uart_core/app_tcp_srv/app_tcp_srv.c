#include "app_tcp_srv.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_main.h"
#include "app_uart_srv.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "lwip/tcp.h"

static const char *TAG = "app_tcp_srv";

typedef struct {
    uart_port_t uart_num;
    int tcp_port;
    int listen_sock;
    int client_sock;
    TaskHandle_t task_handle;
    volatile bool running;
    const char *name;
} tcp_srv_t;

static tcp_srv_t s_servers[2];

static int create_listen_socket(int port)
{
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() failed: errno %d", errno);
        return -1;
    }

    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        ESP_LOGE(TAG, "bind() port %d failed: errno %d", port, errno);
        close(sock);
        return -1;
    }

    if (listen(sock, 1) != 0) {
        ESP_LOGE(TAG, "listen() failed: errno %d", errno);
        close(sock);
        return -1;
    }

    return sock;
}

static int send_all(int sock, const uint8_t *data, size_t len)
{
    size_t sent_total = 0;

    while (sent_total < len) {
        int sent = send(sock, data + sent_total, len - sent_total, 0);
        if (sent > 0) {
            sent_total += (size_t)sent;
            continue;
        }

        if (sent == 0) {
            break;
        }

        if (errno == EINTR) {
            continue;
        }

        return -1;
    }

    return (int)sent_total;
}

static void tcp_bridge_task(void *arg)
{
    tcp_srv_t *srv = (tcp_srv_t *)arg;
    uart_service_t *uart_svc = app_uart_srv_get(srv->uart_num);

    if (!uart_svc) {
        ESP_LOGE(TAG, "[%s] UART service not found", srv->name);
        srv->task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    srv->listen_sock = create_listen_socket(srv->tcp_port);
    if (srv->listen_sock < 0) {
        srv->task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "[%s] Listening on port %d", srv->name, srv->tcp_port);

    while (srv->running) {
        fd_set accept_fds;
        FD_ZERO(&accept_fds);
        FD_SET(srv->listen_sock, &accept_fds);
        struct timeval accept_tv = { .tv_sec = 0, .tv_usec = 50000 };

        int accept_sel = select(srv->listen_sock + 1, &accept_fds, NULL, NULL, &accept_tv);
        if (accept_sel < 0) {
            if (!srv->running) {
                break;
            }
            ESP_LOGW(TAG, "[%s] listen select() failed: errno %d", srv->name, errno);
            continue;
        }
        if (accept_sel == 0 || !FD_ISSET(srv->listen_sock, &accept_fds)) {
            continue;
        }

        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_sock = accept(srv->listen_sock, (struct sockaddr *)&client_addr, &addr_len);
        if (client_sock < 0) {
            if (!srv->running) {
                break;
            }
            ESP_LOGW(TAG, "[%s] accept() failed: errno %d", srv->name, errno);
            continue;
        }

        srv->client_sock = client_sock;
        ESP_LOGI(TAG, "[%s] Client connected: %s:%d",
                 srv->name, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        int keep_alive = 1;
        int idle = 5;
        int interval = 3;
        int count = 3;
        struct timeval io_timeout = { .tv_sec = 0, .tv_usec = 200000 };
        setsockopt(client_sock, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
        setsockopt(client_sock, SOL_SOCKET, SO_SNDTIMEO, &io_timeout, sizeof(io_timeout));
        setsockopt(client_sock, SOL_SOCKET, SO_RCVTIMEO, &io_timeout, sizeof(io_timeout));

        uint8_t *tcp_buf = malloc(TCP_RECV_BUF_SIZE);
        if (!tcp_buf) {
            ESP_LOGE(TAG, "[%s] malloc failed", srv->name);
            close(client_sock);
            srv->client_sock = -1;
            continue;
        }

        while (srv->running) {
            fd_set read_fds;
            FD_ZERO(&read_fds);
            FD_SET(client_sock, &read_fds);

            struct timeval tv = { .tv_sec = 0, .tv_usec = 50000 };
            int sel = select(client_sock + 1, &read_fds, NULL, NULL, &tv);
            if (sel < 0) {
                if (!srv->running) {
                    break;
                }
                ESP_LOGW(TAG, "[%s] select() error: errno %d", srv->name, errno);
                break;
            }

            if (sel > 0 && FD_ISSET(client_sock, &read_fds)) {
                int len = recv(client_sock, tcp_buf, TCP_RECV_BUF_SIZE, 0);
                if (len <= 0) {
                    if (len == 0) {
                        ESP_LOGI(TAG, "[%s] Client disconnected", srv->name);
                    } else {
                        ESP_LOGW(TAG, "[%s] recv() error: errno %d", srv->name, errno);
                    }
                    break;
                }

                esp_err_t err = app_uart_srv_send(srv->uart_num, tcp_buf, (size_t)len);
                if (err != ESP_OK) {
                    ESP_LOGW(TAG, "[%s] UART enqueue failed: %s", srv->name, esp_err_to_name(err));
                }
            }

            size_t item_size = 0;
            uint8_t *uart_data = (uint8_t *)xRingbufferReceive(uart_svc->tx_ringbuf, &item_size, 0);
            if (uart_data && item_size > 0) {
                int sent = send_all(client_sock, uart_data, item_size);
                if (sent < 0 || (size_t)sent != item_size) {
                    ESP_LOGW(TAG, "[%s] send() incomplete/error: sent=%d expected=%u errno=%d",
                             srv->name, sent, (unsigned)item_size, errno);
                    vRingbufferReturnItem(uart_svc->tx_ringbuf, uart_data);
                    break;
                }

                vRingbufferReturnItem(uart_svc->tx_ringbuf, uart_data);
            }
        }

        free(tcp_buf);
        close(client_sock);
        srv->client_sock = -1;
        ESP_LOGI(TAG, "[%s] Client session ended", srv->name);
    }

    if (srv->listen_sock >= 0) {
        close(srv->listen_sock);
        srv->listen_sock = -1;
    }

    srv->task_handle = NULL;
    ESP_LOGI(TAG, "[%s] Bridge task exiting", srv->name);
    vTaskDelete(NULL);
}

esp_err_t app_tcp_srv_init(void)
{
    s_servers[0] = (tcp_srv_t){
        .uart_num = UART_NUM_1,
        .tcp_port = g_config.tcp_port_uart1,
        .listen_sock = -1,
        .client_sock = -1,
        .task_handle = NULL,
        .running = false,
        .name = "TCP-UART1",
    };

    s_servers[1] = (tcp_srv_t){
        .uart_num = UART_NUM_2,
        .tcp_port = g_config.tcp_port_uart2,
        .listen_sock = -1,
        .client_sock = -1,
        .task_handle = NULL,
        .running = false,
        .name = "TCP-UART2",
    };

    return ESP_OK;
}

void app_tcp_srv_start(void)
{
    for (int i = 0; i < 2; i++) {
        s_servers[i].running = true;

        char name[16];
        snprintf(name, sizeof(name), "tcp_br%d", i);
        if (xTaskCreate(tcp_bridge_task, name, TCP_SRV_TASK_STACK, &s_servers[i],
                        TCP_SRV_TASK_PRIORITY, &s_servers[i].task_handle) != pdPASS) {
            s_servers[i].running = false;
            ESP_LOGE(TAG, "[%s] failed to create bridge task", s_servers[i].name);
            continue;
        }

        ESP_LOGI(TAG, "[%s] started on port %d", s_servers[i].name, s_servers[i].tcp_port);
    }
}

void app_tcp_srv_stop(void)
{
    for (int i = 0; i < 2; i++) {
        s_servers[i].running = false;
    }
}
