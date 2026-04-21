# Cloud UART Server

基于 ESP32-S3 的双路 TCP-UART 透明传输服务器，支持 WiFi 联网、UDP 设备发现、命令行配置和远程目标设备控制。

---

## 功能特性

- **双路 TCP-UART 桥接**：同时支持 UART1 和 UART2，每个 UART 对应独立的 TCP 端口
- **透明传输**：TCP 客户端与 UART 设备之间双向实时数据转发
- **UDP 设备发现**：局域网内广播发现设备，自动获取 IP、端口和设备信息
- **交互式 CLI**：通过 UART0 提供命令行接口，支持查看/修改配置、保存、重启
- **NVS 配置持久化**：所有配置保存到 Flash，掉电不丢失
- **启动模式检测**：支持三连上电进入配置模式，方便无网络时的本地排障
- **静态 IP / DHCP**：WiFi 支持动态获取或静态 IP 配置
- **目标设备控制**：可选的 GPIO 控制功能，支持远程复位外部芯片或使其进入 Bootloader
- **OTA 预留**：已预留空中升级接口，可后续扩展

---

## 硬件

| 参数 | 说明 |
|------|------|
| 芯片 | ESP32-S3 |
| Flash | 16 MB |
| 框架 | ESP-IDF v5.x |

### 引脚定义

| 功能 | 引脚 | 说明 |
|------|------|------|
| UART0 TX/RX | GPIO20/21 | 内置 USB-Serial，用于 CLI 调试和配置 |
| UART1 TX/RX | GPIO4/5 | 连接外部串口设备 #1 |
| UART2 TX/RX | GPIO6/7 | 连接外部串口设备 #2 |
| TARGET RESET | GPIO12 | 外部芯片复位控制（开漏输出，需使能 `target_ctrl`） |
| TARGET BOOT | GPIO13 | 外部芯片 Boot 控制（开漏输出，需使能 `target_ctrl`） |

> 引脚定义位于 `components/app_config/app_main.h`，可根据实际硬件修改。

---

## 软件架构

```
main/
└── main.c              # 程序入口，初始化所有组件

components/
├── app_config/         # NVS 配置管理（加载/保存/默认值）
├── app_boot_mode/      # 启动模式检测（正常/配置/安全）
├── app_cli/            # 命令行接口（UART0）
├── app_wifi/           # WiFi STA 连接管理
├── app_uart_srv/       # UART 驱动与环形缓冲区
├── app_tcp_srv/        # TCP 服务器与 UART 桥接
├── app_udp_discovery/  # UDP 设备发现服务
├── app_target_ctrl/    # 外部芯片 GPIO 控制
└── app_ota/            # OTA 升级（占位）
```

---

## 快速开始

### 1. 构建与烧录

```bash
# 配置项目（首次或修改 sdkconfig 后）
idf.py set-target esp32s3

# 编译
idf.py build

# 烧录并打开串口监视器（将 COMx 替换为实际串口号）
idf.py -p COMx flash monitor
```

### 2. 首次配置

烧录后设备自动进入正常模式，但 WiFi 未配置，会提示：

```
No WiFi SSID configured - use CLI to set 'wifi.ssid' and 'wifi.pass'
```

在串口终端中使用 CLI 配置：

```
cloud_uart> wifi.ssid YourSSID
cloud_uart> wifi.pass YourPassword
cloud_uart> save
cloud_uart> reboot
```

支持静态 IP（可选）：

```
cloud_uart> wifi.mode static
cloud_uart> wifi.ip 192.168.1.100
cloud_uart> wifi.mask 255.255.255.0
cloud_uart> wifi.gw 192.168.1.1
cloud_uart> save
cloud_uart> reboot
```

---

## CLI 命令参考

通过 UART0 连接到设备即可进入交互式命令行。

| 命令 | 说明 | 示例 |
|------|------|------|
| `help` | 显示所有命令 | `help` |
| `show` | 显示当前完整配置 | `show` |
| `save` | 保存配置到 NVS | `save` |
| `reboot` | 重启设备 | `reboot` |
| `factory_reset` | 恢复出厂设置并重启 | `factory_reset` |
| `wifi.ssid` | 设置 WiFi 名称 | `wifi.ssid MyAP` |
| `wifi.pass` | 设置 WiFi 密码 | `wifi.pass 12345678` |
| `wifi.mode` | 设置 IP 模式 | `wifi.mode dhcp` / `wifi.mode static` |
| `wifi.ip` | 设置静态 IP | `wifi.ip 192.168.1.100` |
| `wifi.mask` | 设置子网掩码 | `wifi.mask 255.255.255.0` |
| `wifi.gw` | 设置网关 | `wifi.gw 192.168.1.1` |
| `uart1.baud` | 设置 UART1 波特率 | `uart1.baud 115200` |
| `uart2.baud` | 设置 UART2 波特率 | `uart2.baud 921600` |
| `token` | 设置管理令牌 | `token admin123` |
| `device.name` | 设置设备名称 | `device.name uart_bridge_01` |
| `ip` | 显示当前 IP 地址 | `ip` |

---

## 网络服务

### TCP 桥接端口

| UART | 默认 TCP 端口 | 说明 |
|------|--------------|------|
| UART1 | 8081 | 连接此端口可与 UART1 透明通信 |
| UART2 | 8082 | 连接此端口可与 UART2 透明通信 |

> 端口可通过 CLI 的 `show` 查看，当前版本需修改代码或 NVS 键值调整端口。

### UDP 发现协议

设备在 UDP `9090` 端口监听发现请求。

**请求格式**（客户端广播）：
```
CLOUD_UART_DISCOVER
```

**响应格式**：
```
CLOUD_UART_RESPONSE|name=<设备名>|ip=<IP>|ver=<版本>|tcp1=<端口1>|tcp2=<端口2>|online=<0/1>
```

示例：
```
CLOUD_UART_RESPONSE|name=esp32s3_cloud_uart|ip=192.168.1.105|ver=1.0.0|tcp1=8081|tcp2=8082|online=1
```

---

## 启动模式

设备支持三种启动模式：

| 模式 | 触发条件 | 行为 |
|------|----------|------|
| **NORMAL** | 默认 | 启动所有网络服务（WiFi、TCP、UDP） |
| **CONFIG** | 连续快速上电 3 次 | 仅启动 CLI，用于无网络时本地排障和配置 |
| **SAFE** | NVS 打开失败 | 功能受限，仅保留 CLI |

**进入配置模式**：在 8 秒内连续断电上电 3 次，设备进入 CONFIG 模式，此时可连接串口修改配置后执行 `save` + `reboot`。

---

## 分区表

`partitions_esp32s3_16Mb.csv`（16MB Flash，支持 OTA）：

| 分区 | 类型 | 大小 | 说明 |
|------|------|------|------|
| nvs | data | 24 KB | 非易失性存储（配置数据） |
| phy_init | data | 4 KB | PHY 校准数据 |
| otadata | data | 8 KB | OTA 升级数据 |
| ota_0 | app | 1.5 MB | OTA 应用程序分区 0 |
| ota_1 | app | 1.5 MB | OTA 应用程序分区 1 |
| vfs | data | 8 MB | FAT 文件系统 |
| storage | data | 4 MB | SPIFFS 存储 |

---

## 开发环境

- [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) v5.x（本项目使用 v5.5.4）
- VS Code + [ESP-IDF 插件](https://github.com/espressif/vscode-esp-idf-extension)
- 或 DevContainer（本项目已配置 `.devcontainer/`）

---

## 配置默认值

首次启动或恢复出厂设置后，设备使用以下默认值：

| 配置项 | 默认值 |
|--------|--------|
| WiFi SSID | (空) |
| WiFi 密码 | (空) |
| IP 模式 | DHCP |
| 设备名称 | `esp32s3_cloud_uart` |
| 管理令牌 | `admin123` |
| UART1/UART2 波特率 | 115200 |
| UART 数据位/停止位/校验 | 8 / 1 / 无 |
| TCP 端口 UART1 | 8081 |
| TCP 端口 UART2 | 8082 |
| UDP 发现端口 | 9090 |
| UDP 发现 | 启用 |
| 目标设备控制 | 禁用 |

---

## 许可证

MIT License
