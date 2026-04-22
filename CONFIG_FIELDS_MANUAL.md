# Cloud UART 配置字段速查手册

更新时间: 2026-04-23  
适用固件: `components/cloud_uart_core` 当前实现（`CLOUD_UART_CONFIG_GET/SET`）

## 1. 使用范围

本手册用于快速查询以下内容:

- UDP 管理协议可读写的**完整配置字段**
- 每个字段的类型、默认值、说明
- 协议字段名与 NVS 持久化键名映射
- 旧字段别名兼容关系

相关实现文件:

- `components/cloud_uart_core/app_udp_discovery/app_udp_discovery.c`
- `components/cloud_uart_core/app_config/app_config.h`
- `components/cloud_uart_core/app_config/app_config.c`

## 2. 协议总览

### 2.1 认证

```text
CLOUD_UART_AUTH|user=<username>|pass=<password>
CLOUD_UART_AUTH_OK|token=<32-char-hex>
CLOUD_UART_AUTH_FAIL
```

### 2.2 读取配置

```text
CLOUD_UART_CONFIG_GET|token=<token>
CLOUD_UART_OK|key1=value1|key2=value2|...
```

### 2.3 设置单项配置

```text
CLOUD_UART_CONFIG_SET|token=<token>|key=<key>|value=<value>
CLOUD_UART_OK
CLOUD_UART_FAIL|error=<reason>
```

### 2.4 保存 / 重启 / OTA

```text
CLOUD_UART_SAVE|token=<token>
CLOUD_UART_REBOOT|token=<token>
CLOUD_UART_OTA|token=<token>|url=<https-url>
```

## 3. 全字段清单（文档全覆盖）

### 3.1 WiFi

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `wifi_ssid` | string | `""` | WiFi SSID |
| `wifi_password` | string | `""` | WiFi 密码 |
| `wifi_dhcp_enable` | bool | `true` | 是否启用 DHCP |
| `wifi_static_ip` | string | `"192.168.1.100"` | 静态 IP |
| `wifi_gateway` | string | `"192.168.1.1"` | 网关 |
| `wifi_netmask` | string | `"255.255.255.0"` | 子网掩码 |

### 3.2 Device

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `device_name` | string | `"esp32s3_cloud_uart"` | 设备名称 |
| `admin_token` | string | `"admin123"` | 管理令牌字段（配置项） |
| `admin_user` | string | `"admin"` | 管理用户名 |
| `admin_password` | string | `"admin"` | 管理密码 |

### 3.3 UART1

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `uart1_baud` | int | `115200` | UART1 波特率 |
| `uart1_data_bits` | int | `8` | UART1 数据位 |
| `uart1_stop_bits` | int | `1` | UART1 停止位 |
| `uart1_parity` | int | `0` | UART1 校验位（通常 0/1/2） |

### 3.4 UART2

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `uart2_baud` | int | `115200` | UART2 波特率 |
| `uart2_data_bits` | int | `8` | UART2 数据位 |
| `uart2_stop_bits` | int | `1` | UART2 停止位 |
| `uart2_parity` | int | `0` | UART2 校验位（通常 0/1/2） |

### 3.5 Network

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `tcp_port_uart1` | int | `8081` | UART1 TCP 端口 |
| `tcp_port_uart2` | int | `8082` | UART2 TCP 端口 |
| `udp_port` | int | `9090` | UDP 管理/发现端口 |
| `udp_discovery_enable` | bool | `true` | 是否开启 UDP 发现 |
| `target_ctrl_enable` | bool | `false` | 目标控制开关 |

### 3.6 LED

| Key | 类型 | 默认值 | 说明 |
|---|---|---|---|
| `status_led_enable` | bool | `true` | 状态灯启用 |
| `status_led_gpio` | int | `21` | 状态灯 GPIO |
| `status_led_brightness` | int | `48` | 状态灯亮度 |
| `status_led_order` | string | `"GRB"` | 颜色顺序，3 字符排列（如 GRB/RGB/BRG） |

## 4. 布尔值与格式说明

固件布尔值解析支持（`CONFIG_SET`）:

- 真值: `1` / `true` / `yes` / `on`（大小写不敏感）
- 其余按假值处理（建议使用 `1` 或 `0`）

建议发送规范:

- bool: `1` / `0`
- int: 十进制整数
- string: 不含分隔符 `|`

## 5. 旧字段别名兼容表

为兼容旧版上位机，固件 `CONFIG_SET` 还接受以下别名:

| 规范 Key | 兼容别名 |
|---|---|
| `wifi_dhcp_enable` | `wifi_dhcp`, `dhcp` |
| `wifi_static_ip` | `wifi_ip`, `ip` |
| `wifi_gateway` | `wifi_gw`, `gw` |
| `wifi_netmask` | `wifi_mask`, `mask` |
| `tcp_port_uart1` | `tcp1` |
| `tcp_port_uart2` | `tcp2` |
| `udp_port` | `udp` |
| `udp_discovery_enable` | `udp_disc` |
| `target_ctrl_enable` | `target_ctrl` |
| `status_led_enable` | `led_enable` |
| `status_led_gpio` | `led_gpio` |
| `status_led_brightness` | `led_brightness` |
| `status_led_order` | `led_order` |

说明:

- `CONFIG_GET` 返回的是**规范 Key**（文档键名）
- 建议新代码只使用规范 Key

## 6. 协议 Key 与 NVS Key 映射

配置在 NVS 中持久化时，部分 key 与协议字段不同:

| 协议 Key | NVS Key |
|---|---|
| `wifi_ssid` | `wifi_ssid` |
| `wifi_password` | `wifi_password` |
| `wifi_dhcp_enable` | `wifi_dhcp` |
| `wifi_static_ip` | `wifi_ip` |
| `wifi_gateway` | `wifi_gw` |
| `wifi_netmask` | `wifi_mask` |
| `device_name` | `device_name` |
| `admin_token` | `admin_token` |
| `admin_user` | `admin_user` |
| `admin_password` | `admin_pass` |
| `uart1_baud` | `uart1_baud` |
| `uart1_data_bits` | `uart1_data_bits` |
| `uart1_stop_bits` | `uart1_stop_bits` |
| `uart1_parity` | `uart1_parity` |
| `uart2_baud` | `uart2_baud` |
| `uart2_data_bits` | `uart2_data_bits` |
| `uart2_stop_bits` | `uart2_stop_bits` |
| `uart2_parity` | `uart2_parity` |
| `tcp_port_uart1` | `tcp_port_uart1` |
| `tcp_port_uart2` | `tcp_port_uart2` |
| `udp_port` | `udp_port` |
| `udp_discovery_enable` | `udp_disc` |
| `target_ctrl_enable` | `target_ctrl` |
| `status_led_enable` | `led_enable` |
| `status_led_gpio` | `led_gpio` |
| `status_led_brightness` | `led_brightness` |
| `status_led_order` | `led_order` |

## 7. 快速命令示例

### 7.1 获取配置

```text
CLOUD_UART_CONFIG_GET|token=<token>
```

### 7.2 修改单项

```text
CLOUD_UART_CONFIG_SET|token=<token>|key=wifi_ssid|value=MyWiFi
CLOUD_UART_CONFIG_SET|token=<token>|key=wifi_dhcp_enable|value=1
CLOUD_UART_CONFIG_SET|token=<token>|key=uart1_baud|value=921600
```

### 7.3 保存并重启

```text
CLOUD_UART_SAVE|token=<token>
CLOUD_UART_REBOOT|token=<token>
```

## 8. 常见问题排查

### 8.1 `CLOUD_UART_FAIL` 且无 error 字段

通常是 token 会话失效。重新 `AUTH` 后重试。

### 8.2 `CLOUD_UART_FAIL|error=unknown_key:<key>`

字段名不在支持列表，检查是否使用了规范 Key。

### 8.3 读取“字段不全”

需确认固件版本已包含全字段 `CONFIG_GET` 实现，并重新烧录。

