# Cloud UART Server

基于 `ESP32-S3` 的远程串口模块，提供双路 `TCP <-> UART` 透明传输，并集成：

- 本地串口 `CLI` 配置
- `UDP` 设备发现
- 连续快速上电 3 次进入配置模式
- `HTTPS OTA`
- `WS2812` 状态灯

详细使用说明请看：[USER_MANUAL.md](./USER_MANUAL.md)

## 功能特性

- `UART1` 和 `UART2` 独立映射到 TCP 端口
- `UART0` 用作日志、维护和本地配置口
- 支持 `DHCP` 和静态 `IP`
- 支持 `NVS` 持久化配置
- 支持状态灯 GPIO、亮度、RGB 顺序配置
- 支持通过 `HTTPS URL` 执行 OTA

## 默认资源

定义位于 [app_main.h](/h:/espressif/esp32s3/cloud_uart/components/cloud_uart_core/app_config/app_main.h)

| 功能 | 默认引脚 / 端口 |
| --- | --- |
| UART1 TX/RX | `GPIO4 / GPIO5` |
| UART2 TX/RX | `GPIO6 / GPIO7` |
| TARGET RESET | `GPIO12` |
| TARGET BOOT | `GPIO13` |
| 状态灯 | `GPIO21` |
| UART1 TCP | `8081` |
| UART2 TCP | `8082` |
| UDP 发现 | `9090` |

## 快速开始

### 1. 编译和烧录

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```

### 2. 首次配网

```text
cloud_uart> wifi.ssid YourSSID
cloud_uart> wifi.pass YourPassword
cloud_uart> save
cloud_uart> reboot
```

### 3. 访问串口服务

- 连接 `TCP 8081` 访问 `UART1`
- 连接 `TCP 8082` 访问 `UART2`
- 向 `UDP 9090` 广播 `CLOUD_UART_DISCOVER` 可发现设备
- 通过 `UDP 9090` 发送 `CLOUD_UART_AUTH` 认证后可远程管理（配置、OTA、重启）

### 4. 校准 RGB 灯顺序

```text
cloud_uart> led.rgb 255 0 0
cloud_uart> led.rgb 0 255 0
cloud_uart> led.rgb 0 0 255
cloud_uart> led.order rgb
cloud_uart> save
cloud_uart> reboot
```

### 5. OTA 升级

```text
cloud_uart> ota https://your-server/path/firmware.bin
```

## 配置模式

设备启动后，如果在约 `8 秒` 内连续快速上电 `3 次`，会进入配置模式：

- 仅启动 `CLI`
- 不启动正常网络服务
- 可使用全部 CLI 命令（包括修改配置、OTA 等）
- 普通模式下仅可使用 `help`、`show`、`ip` 查看信息

## 状态灯

逻辑颜色定义：

- 配置模式：黄色
- Wi-Fi 未连接：红色
- Wi-Fi 已连接：绿色
- OTA 进行中：蓝色
- OTA 成功：白色
- 错误状态：洋红色

如果实际显示颜色不对，通常是灯珠颜色顺序与默认配置不一致，可通过 `led.order` 修正。

## 常用命令

> 普通模式下只能使用只读命令（`help`、`show`、`ip`），修改类命令需进入配置模式后使用。

只读命令（所有模式）：

- `show`
- `ip`

修改命令（配置模式可用）：

- `save`
- `reboot`
- `factory_reset`
- `wifi.ssid <ssid>`
- `wifi.pass <password>`
- `wifi.mode dhcp|static`
- `wifi.ip <ip>`
- `wifi.mask <mask>`
- `wifi.gw <gw>`
- `uart1.baud <rate>`
- `uart2.baud <rate>`
- `device.name <name>`
- `token <value>`
- `admin.user <username>`
- `admin.pass <password>`
- `led.enable on|off`
- `led.gpio <gpio>`
- `led.brightness <0-255>`
- `led.order rgb|rbg|grb|gbr|brg|bgr`
- `led.test red|green|blue|yellow|cyan|magenta|white|off`
- `led.rgb <r> <g> <b>`
- `ota <https-url>`

## 项目结构

```text
main/
  main.c
components/
  cloud_uart_core/
    app_config/
    app_boot_mode/
    app_cli/
    app_wifi/
    app_uart_srv/
    app_tcp_srv/
    app_udp_discovery/
    app_target_ctrl/
    app_ota/
    app_status_led/
```

## 更多文档

- 详细手册：[USER_MANUAL.md](./USER_MANUAL.md)
- AI 开发上下文：[AI_DEV_CONTEXT.md](./AI_DEV_CONTEXT.md)
- 设计任务书：[promptA.md](./promptA.md)
