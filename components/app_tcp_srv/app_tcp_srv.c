/**
 * @file app_tcp_srv.c
 * @brief TCP-UART 透明桥接实现
 *
 * 为每个 UART 端口创建独立的 TCP 服务器：
 * - 监听指定端口，接受客户端连接
 * - 使用 select() 实现非阻塞 TCP 读取
 * - TCP -> UART：收到数据后通过 app_uart_srv_send() 转发
 * - UART -> TCP：从 UART 服务的 tx_ringbuf 读取数据发送给客户端
 * - 支持 TCP KeepAlive 检测连接断开
 */

#include "app_tcp_srv.h"
#include "app_uart_srv.h"
#include "app_main.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "app_tcp_srv";

/**
 * @brief TCP 服务器上下文结构体
 */
typedef struct {
    uart_port_t uart_num;       /**< 关联的 UART 端口号 */
    int tcp_port;               /**< TCP 监听端口 */
    int listen_sock;            /**< 监听套接字 */
    volatile bool running;      /**< 运行状态标志 */
    const char *name;           /**< 服务名称 */
} tcp_srv_t;

/* UART1 和 UART2 对应的 TCP 服务器实例 */
static tcp_srv_t s_servers[2];

/**
 * @brief 初始化 TCP 服务模块
 */
esp_err_t app_tcp_srv_init(void)
{
    s_servers[0] = (tcp_srv_t){
        .uart_num = UART_NUM_1,
        .tcp_port = g_config.tcp_port_uart1,
        .listen_sock = -1,
        .running = false,
        .name = "TCP-UART1",
    };
    s_servers[1] = (tcp_srv_t){
        .uart_num = UART_NUM_2,
        .tcp_port = g_config.tcp_port_uart2,
        .listen_sock = -1,
        .running = false,
        .name = "TCP-UART2",
    };
    return ESP_OK;
}

/**
 * @brief 创建 TCP 监听套接字
 * @param port 监听端口
 * @return 套接字描述符，失败返回 -1
 */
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

/**
 * @brief TCP 桥接任务
 *
 * 处理单个 TCP 端口的完整生命周期：
 * 1. 创建监听套接字
 * 2. 循环 accept() 等待客户端
 * 3. 客户端连接后双向转发数据
 * 4. 客户端断开或出错后回到 accept()
 */
static void tcp_bridge_task(void *arg)
{
    tcp_srv_t *srv = (tcp_srv_t *)arg;
    uart_service_t *uart_svc = app_uart_srv_get(srv->uart_num);

    if (!uart_svc) {
        ESP_LOGE(TAG, "[%s] UART service not found", srv->name);
        vTaskDelete(NULL);
        return;
    }

    srv->listen_sock = create_listen_socket(srv->tcp_port);
    if (srv->listen_sock < 0) {
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "[%s] Listening on port %d", srv->name, srv->tcp_port);

    while (srv->running) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_sock = accept(srv->listen_sock, (struct sockaddr *)&client_addr, &addr_len);
        if (client_sock < 0) {
            if (srv->running) ESP_LOGW(TAG, "[%s] accept() failed: errno %d", srv->name, errno);
            continue;
        }

        ESP_LOGI(TAG, "[%s] Client connected: %s:%d",
                 srv->name, inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        /* 配置 TCP KeepAlive，检测连接异常断开 */
        int keep_alive = 1;
        int idle = 5;
        int interval = 3;
        int count = 3;
        setsockopt(client_sock, SOL_SOCKET, SO_KEEPALIVE, &keep_alive, sizeof(keep_alive));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
        setsockopt(client_sock, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));

        uint8_t *tcp_buf = malloc(TCP_RECV_BUF_SIZE);
        if (!tcp_buf) {
            ESP_LOGE(TAG, "[%s] malloc failed", srv->name);
            close(client_sock);
            continue;
        }

        while (srv->running) {
            fd_set read_fds;
            FD_ZERO(&read_fds);
            FD_SET(client_sock, &read_fds);

            struct timeval tv = { .tv_sec = 0, .tv_usec = 50000 }; // 50ms timeout
            int sel = select(client_sock + 1, &read_fds, NULL, NULL, &tv);
            if (sel < 0) {
                ESP_LOGW(TAG, "[%s] select() error: errno %d", srv->name, errno);
                break;
            }

            /* TCP -> UART：读取 TCP 数据并转发到 UART */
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
                app_uart_srv_send(srv->uart_num, tcp_buf, len);
            }

            /* UART -> TCP：从 UART 环形缓冲区读取数据发送给客户端 */
            size_t item_size = 0;
            uint8_t *uart_data = (uint8_t *)xRingbufferReceive(uart_svc->tx_ringbuf, &item_size, 0);
            if (uart_data && item_size > 0) {
                int sent = send(client_sock, uart_data, item_size, 0);
                if (sent < 0) {
                    ESP_LOGW(TAG, "[%s] send() error: errno %d", srv->name, errno);
                    vRingbufferReturnItem(uart_svc->tx_ringbuf, uart_data);
                    break;
                }
                vRingbufferReturnItem(uart_svc->tx_ringbuf, uart_data);
            }
        }

        free(tcp_buf);
        close(client_sock);
        ESP_LOGI(TAG, "[%s] Client session ended", srv->name);
    }

    if (srv->listen_sock >= 0) {
        close(srv->listen_sock);
        srv->listen_sock = -1;
    }

    ESP_LOGI(TAG, "[%s] Bridge task exiting", srv->name);
    vTaskDelete(NULL);
}

/**
 * @brief 启动 TCP 桥接服务
 */
void app_tcp_srv_start(void)
{
    for (int i = 0; i < 2; i++) {
        s_servers[i].running = true;
        char name[16];
        snprintf(name, sizeof(name), "tcp_br%d", i);
        xTaskCreate(tcp_bridge_task, name, TCP_SRV_TASK_STACK, &s_servers[i], TCP_SRV_TASK_PRIORITY, NULL);
        ESP_LOGI(TAG, "[%s] started on port %d", s_servers[i].name, s_servers[i].tcp_port);
    }
}

/**
 * @brief 停止 TCP 服务
 */
void app_tcp_srv_stop(void)
{
    for (int i = 0; i < 2; i++) {
        s_servers[i].running = false;
        if (s_servers[i].listen_sock >= 0) {
            close(s_servers[i].listen_sock);
            s_servers[i].listen_sock = -1;
        }
    }
}
