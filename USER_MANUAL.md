# Cloud UART Server 使用手册

## 1. 项目简介

`Cloud UART Server` 是一个基于 `ESP32-S3` 的远程串口模块，目标是把串口设备通过网络暴露出来，方便调试、维护和远程升级。

当前版本包含以下能力：

- `UART1` 和 `UART2` 通过 `TCP` 透明传输
- `UART0` 作为本地配置串口
- `UDP` 广播发现
- `HTTPS OTA`
- `WS2812` 状态灯
- 连续快速上电 3 次进入配置模式

## 2. 硬件资源

硬件宏定义位于 [app_main.h](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_config/app_main.h)

### 2.1 默认 GPIO

- `UART1 TX`: `GPIO4`
- `UART1 RX`: `GPIO5`
- `UART2 TX`: `GPIO6`
- `UART2 RX`: `GPIO7`
- `TARGET RESET`: `GPIO12`
- `TARGET BOOT`: `GPIO13`
- `Status LED`: 默认 `GPIO21`

### 2.2 UART 角色建议

- `UART0`
  - 用于日志、CLI、现场维护
- `UART1`
  - 作为主业务串口，默认 TCP 端口 `8081`
- `UART2`
  - 作为第二业务串口，默认 TCP 端口 `8082`

## 3. 编译与烧录

### 3.1 构建环境

- `ESP-IDF v5.5.x`
- `ESP32-S3`

### 3.2 基本命令

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```

如果使用 VS Code 的 ESP-IDF 插件，也可以直接使用插件完成构建和烧录。

## 4. 首次启动与配网

### 4.1 首次启动

如果还没有保存 Wi-Fi 信息，设备不会正常联网，会等待你在串口 CLI 中设置参数。

> **注意**：修改配置需要先进入配置模式（连续快速上电 3 次），普通模式下只能使用 `help`、`show`、`ip` 命令查看信息。

### 4.2 DHCP 配网

```text
cloud_uart> wifi.ssid YourSSID
cloud_uart> wifi.pass YourPassword
cloud_uart> save
cloud_uart> reboot
```

### 4.3 静态 IP 配网

```text
cloud_uart> wifi.ssid YourSSID
cloud_uart> wifi.pass YourPassword
cloud_uart> wifi.mode static
cloud_uart> wifi.ip 192.168.5.20
cloud_uart> wifi.mask 255.255.255.0
cloud_uart> wifi.gw 192.168.5.1
cloud_uart> save
cloud_uart> reboot
```

### 4.4 查看当前状态

```text
cloud_uart> show
cloud_uart> ip
```

## 5. 配置模式

### 5.1 进入方式

如果在设备启动后的大约 `8 秒` 内连续快速上电 `3 次`，设备会进入配置模式。

### 5.2 配置模式特征

- 只启动 `CLI`
- 不启动 Wi-Fi TCP/UDP 服务
- 状态灯逻辑颜色为黄色
- 可使用全部 CLI 命令（包括修改配置、重启等操作）

### 5.3 普通模式 CLI 限制

在普通模式下，`UART0` 的 `CLI` 只能使用以下只读命令：

- `help` — 查看可用命令
- `show` — 查看当前配置
- `ip` — 查看当前 IP 地址

如需修改配置（如 Wi-Fi、串口参数、LED 设置、OTA 等），请先进入配置模式。

### 5.3 典型用途

- Wi-Fi 配错，设备连不上网
- 想修改 LED GPIO 或灯珠颜色顺序
- 想恢复到可维护状态

## 6. 网络服务

### 6.1 TCP 串口服务

- `UART1 -> TCP 8081`
- `UART2 -> TCP 8082`

连到对应端口后，就可以和外部串口设备做透明通信。

### 6.2 UDP 发现

监听端口：`9090`

发现请求：

```text
CLOUD_UART_DISCOVER
```

响应示例：

```text
CLOUD_UART_RESPONSE|name=esp32s3_cloud_uart|ip=192.168.5.4|ver=1.0.0|tcp1=8081|tcp2=8082|online=1
```

### 6.3 UDP 远程管理

设备支持通过同一 UDP 端口进行远程管理。所有管理命令需要先通过账号密码认证获取令牌，再使用令牌执行操作。

默认管理账号：`admin`，默认密码：`admin`（可通过配置模式 CLI 的 `admin.user` 和 `admin.pass` 命令修改）。

#### 6.3.1 认证

请求：

```text
CLOUD_UART_AUTH|user=admin|pass=admin
```

成功响应：

```text
CLOUD_UART_AUTH_OK|token=a1b2c3d4e5f6...
```

失败响应：

```text
CLOUD_UART_AUTH_FAIL
```

令牌有效期 5 分钟，每次操作自动续期。

#### 6.3.2 获取配置

请求：

```text
CLOUD_UART_CONFIG_GET|token=<token>
```

响应示例：

```text
CLOUD_UART_OK|device_name=esp32s3_cloud_uart|wifi_ssid=MyWiFi|dhcp=1|...
```

#### 6.3.3 修改配置

请求：

```text
CLOUD_UART_CONFIG_SET|token=<token>|key=wifi_ssid|value=NewSSID
```

支持的 key：`wifi_ssid`、`wifi_password`、`wifi_dhcp`、`wifi_ip`、`wifi_gw`、`wifi_mask`、`device_name`、`admin_token`、`admin_user`、`admin_password`、`uart1_baud`、`uart2_baud`、`tcp_port_uart1`、`tcp_port_uart2`、`udp_port`、`led_enable`、`led_brightness`、`led_order`

成功响应：`CLOUD_UART_OK`

失败响应：`CLOUD_UART_FAIL|error=unknown_key:xxx`

#### 6.3.4 保存配置

请求：

```text
CLOUD_UART_SAVE|token=<token>
```

成功响应：`CLOUD_UART_OK`

#### 6.3.5 远程 OTA

请求：

```text
CLOUD_UART_OTA|token=<token>|url=https://example.com/firmware.bin
```

响应：`CLOUD_UART_OTA_STARTING`（OTA 在后台异步执行，成功后自动重启）

#### 6.3.6 远程重启

请求：

```text
CLOUD_UART_REBOOT|token=<token>
```

响应：`CLOUD_UART_OK`

#### 6.3.7 典型远程管理流程

```text
# 1. 发现设备
→ CLOUD_UART_DISCOVER
← CLOUD_UART_RESPONSE|name=esp32s3_cloud_uart|ip=192.168.5.4|...

# 2. 认证
→ CLOUD_UART_AUTH|user=admin|pass=admin
← CLOUD_UART_AUTH_OK|token=a1b2c3...

# 3. 修改配置
→ CLOUD_UART_CONFIG_SET|token=a1b2c3...|key=wifi_ssid|value=NewSSID
← CLOUD_UART_OK

# 4. 保存并重启
→ CLOUD_UART_SAVE|token=a1b2c3...
← CLOUD_UART_OK
→ CLOUD_UART_REBOOT|token=a1b2c3...
← CLOUD_UART_OK
```

## 7. CLI 命令

> **注意**：CLI 命令按模式分为两类。普通模式下只能使用只读命令，修改类命令仅在配置模式和安全模式下可用。

### 7.1 只读命令（所有模式可用）

- `help` — 查看可用命令
- `show` — 查看当前配置
- `ip` — 查看当前 IP 地址

### 7.2 通用命令（配置模式可用）

- `save`
- `reboot`
- `factory_reset`

### 7.3 Wi-Fi 命令（配置模式可用）

- `wifi.ssid <ssid>`
- `wifi.pass <password>`
- `wifi.mode dhcp|static`
- `wifi.ip <ip>`
- `wifi.mask <mask>`
- `wifi.gw <gw>`

### 7.4 串口参数（配置模式可用）

- `uart1.baud <rate>`
- `uart2.baud <rate>`

### 7.5 设备信息（配置模式可用）

- `device.name <name>`
- `token <value>`
- `admin.user <username>` — 设置管理账号（用于 UDP 远程管理认证）
- `admin.pass <password>` — 设置管理密码（用于 UDP 远程管理认证）

### 7.6 状态灯相关命令（配置模式可用）

- `led.enable on|off`
- `led.gpio <gpio>`
- `led.brightness <0-255>`
- `led.order rgb|rbg|grb|gbr|brg|bgr`
- `led.test red|green|blue|yellow|cyan|magenta|white|off`
- `led.rgb <r> <g> <b>`

### 7.7 OTA 命令（配置模式可用）

- `ota <https-url>`

## 8. 状态灯

### 8.1 逻辑颜色定义

- 配置模式：黄色
- Wi-Fi 未连接：红色
- Wi-Fi 已连接：绿色
- OTA 进行中：蓝色
- OTA 成功：白色
- 错误状态：洋红色

### 8.2 默认参数

- 默认 GPIO：`21`
- 默认亮度：`48`
- 默认顺序：`GRB`

### 8.3 校准灯珠颜色顺序

不同 RGB 灯珠的通道顺序不一定相同，所以提供了 `led.order` 配置。

支持的顺序：

- `rgb`
- `rbg`
- `grb`
- `gbr`
- `brg`
- `bgr`

### 8.4 建议的校准流程

先测试原始颜色：

```text
cloud_uart> led.rgb 255 0 0
cloud_uart> led.rgb 0 255 0
cloud_uart> led.rgb 0 0 255
```

如果你发现红绿反了，可以尝试：

```text
cloud_uart> led.order rgb
cloud_uart> save
cloud_uart> reboot
```

或者用命名颜色快速判断：

```text
cloud_uart> led.test red
cloud_uart> led.test green
cloud_uart> led.test blue
```

## 9. OTA 升级

### 9.1 OTA 条件

- 设备已连接 Wi-Fi
- URL 必须是 `HTTPS`
- 服务器可正常访问固件文件

### 9.2 升级命令

```text
cloud_uart> ota https://example.com/firmware.bin
```

### 9.3 升级过程

- OTA 开始后状态灯进入 OTA 颜色
- 下载并写入备用 OTA 分区
- 成功后自动重启到新固件

### 9.4 注意事项

- 当前仅支持 `HTTPS`
- 升级期间不要断电
- 固件需要与你当前的芯片和分区方案匹配

## 10. 目标设备控制

如果启用了目标控制功能，可通过硬件控制外部目标板的：

- `RESET`
- `BOOT`

默认引脚：

- `RESET`: `GPIO12`
- `BOOT`: `GPIO13`

适合后续扩展远程烧录流程。

## 11. 默认配置

默认值定义位于 [app_config.h](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_config/app_config.h)

- 设备名：`esp32s3_cloud_uart`
- 管理令牌：`admin123`
- 管理账号：`admin`
- 管理密码：`admin`
- `UART1` 波特率：`115200`
- `UART2` 波特率：`115200`
- `TCP UART1`：`8081`
- `TCP UART2`：`8082`
- `UDP`：`9090`
- LED 亮度：`48`
- LED 顺序：`GRB`

## 12. 常见问题

### 12.1 上电后连不上 Wi-Fi

处理建议：

- 用串口执行 `show`
- 检查 `wifi.ssid` / `wifi.pass`
- 必要时进入配置模式重新设置

### 12.2 状态灯颜色不对

通常是灯珠顺序问题，不是逻辑问题。

处理方法：

```text
cloud_uart> led.rgb 255 0 0
cloud_uart> led.rgb 0 255 0
cloud_uart> led.rgb 0 0 255
cloud_uart> led.order rgb
cloud_uart> save
cloud_uart> reboot
```

### 12.3 灯不亮

检查：

- `led.enable` 是否关闭
- `led.gpio` 是否设置正确
- 灯珠是否为 `WS2812`
- 供电和地是否共地

### 12.4 OTA 失败

检查：

- 是否已联网
- URL 是否为 `https://`
- 固件地址是否可访问
- 服务器证书链是否正常

### 12.5 如何恢复设备

最快方式：

- 连续快速上电 3 次
- 进入配置模式
- 用串口 CLI 修正参数

## 13. 相关文件

- 项目说明：[README.md](./README.md)
- 主入口：[main.c](/h:/espressif/esp32s3/cloud_uart/main/main.c)
- CLI：[app_cli.c](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_cli/app_cli.c)
- OTA：[app_ota.c](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_ota/app_ota.c)
- 状态灯：[app_status_led.c](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_status_led/app_status_led.c)
- 分区表：[partitions_esp32s3_16Mb.csv](/h:/espressif/esp32s3/cloud_uart/partitions_esp32s3_16Mb.csv)
