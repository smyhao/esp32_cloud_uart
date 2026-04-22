# Cloud UART Host Application - Development Brief

## 1. 项目概述

为 ESP32-S3 远程 UART 模块开发一个 Windows 桌面上位机软件。

- 技术栈: `Wails v3 + Go + Vue 3 + TypeScript`
- 项目位置: `tools/host_app/`
- 核心目标:
  - 设备发现
  - 串口终端
  - 远程配置
  - OTA 升级

目标产品定位:

- 面向开发、调试、维护场景
- 操作路径尽量短
- 信息密度高，但层次清晰
- 风格偏工业工具软件，而不是通用消费类 App

---

## 2. ESP32 设备协议参考

### 2.1 TCP 透明透传

- UART1 默认端口: `8081`
- UART2 默认端口: `8082`
- TCP 收到的原始字节直接转发到 UART，UART 数据也原样回传
- 每个 UART 通道同一时间只允许一个 TCP 客户端
- 新 TCP 连接会顶掉旧连接
- TCP Keepalive:
  - `idle=5s`
  - `interval=3s`
  - `count=3`

### 2.2 UDP 发现与管理协议

- 默认 UDP 端口: `9090`
- 字段分隔符: `|`

#### 2.2.1 设备发现

```text
broadcast: CLOUD_UART_DISCOVER
response:  CLOUD_UART_RESPONSE|name=<name>|ip=<ip>|ver=<ver>|tcp1=<port1>|tcp2=<port2>|online=<1|0>
```

#### 2.2.2 认证

```text
CLOUD_UART_AUTH|user=<username>|pass=<password>
CLOUD_UART_AUTH_OK|token=<32-char-hex>
CLOUD_UART_AUTH_FAIL
```

- Token 5 分钟无操作超时
- 每次有效管理操作都会自动续期
- 同一时间仅允许一个有效会话

#### 2.2.3 配置读取

```text
CLOUD_UART_CONFIG_GET|token=<token>
CLOUD_UART_OK|key1=value1|key2=value2|...
```

#### 2.2.4 配置设置

```text
CLOUD_UART_CONFIG_SET|token=<token>|key=<key>|value=<value>
CLOUD_UART_OK
CLOUD_UART_FAIL
```

#### 2.2.5 保存配置

```text
CLOUD_UART_SAVE|token=<token>
CLOUD_UART_OK
```

#### 2.2.6 重启设备

```text
CLOUD_UART_REBOOT|token=<token>
CLOUD_UART_OK
```

#### 2.2.7 OTA 触发

```text
CLOUD_UART_OTA|token=<token>|url=<https-url>
CLOUD_UART_OTA_STARTING
CLOUD_UART_FAIL
```

### 2.3 配置字段参考

| 分类 | Key | 类型 | 默认值 |
|---|---|---|---|
| WiFi | wifi_ssid | string | `""` |
| WiFi | wifi_password | string | `""` |
| WiFi | wifi_dhcp_enable | bool | `true` |
| WiFi | wifi_static_ip | string | `"192.168.1.100"` |
| WiFi | wifi_gateway | string | `"192.168.1.1"` |
| WiFi | wifi_netmask | string | `"255.255.255.0"` |
| Device | device_name | string | `"esp32s3_cloud_uart"` |
| Device | admin_token | string | `"admin123"` |
| Device | admin_user | string | `"admin"` |
| Device | admin_password | string | `"admin"` |
| UART1 | uart1_baud | int | `115200` |
| UART1 | uart1_data_bits | int | `8` |
| UART1 | uart1_stop_bits | int | `1` |
| UART1 | uart1_parity | int | `0` |
| UART2 | uart2_baud | int | `115200` |
| UART2 | uart2_data_bits | int | `8` |
| UART2 | uart2_stop_bits | int | `1` |
| UART2 | uart2_parity | int | `0` |
| Network | tcp_port_uart1 | int | `8081` |
| Network | tcp_port_uart2 | int | `8082` |
| Network | udp_port | int | `9090` |
| Network | udp_discovery_enable | bool | `true` |
| Network | target_ctrl_enable | bool | `false` |
| LED | status_led_enable | bool | `true` |
| LED | status_led_gpio | int | `21` |
| LED | status_led_brightness | int | `48` |
| LED | status_led_order | string | `"GRB"` |

---

## 3. 功能需求

### 3.1 设备发现

- 一键扫描局域网内设备
- 设备列表展示:
  - 设备名
  - IP
  - 固件版本
  - UART1/UART2 端口
  - 在线状态
- 支持手动添加设备 IP
- 设备列表持久化到本地配置
- 点击设备进入设备工作区

### 3.2 串口终端

- 选择 UART1 或 UART2 建立 TCP 连接
- 接收区支持 ASCII / HEX 切换显示
- 支持时间戳
- 支持自动滚动和暂停滚动
- 发送区支持文本发送和 HEX 发送
- 支持定时发送
- 支持宏命令保存和一键发送
- 支持录制与回放
- 支持本地文件通过 TCP 发送到设备 UART
- 显示连接状态

#### 3.2.1 快捷指令

- 增加“快捷指令”区，支持直接点击发送常用命令
- 每条快捷指令支持:
  - `id`
  - `name`
  - `content`
  - `mode`: `text | hex`
  - `appendNewline`
  - `confirmBeforeSend`
  - `hotkey` 可选
  - `deviceIP` 可选，空表示全局
- 快捷指令支持:
  - 新增
  - 编辑
  - 删除
  - 排序
  - 全局/设备级作用域
  - 本地持久化
- 点击行为:
  - 直接发送
  - 先填充输入框后确认发送

#### 3.2.2 终端易用性增强

- 支持可选 TCP 自动重连
- 按设备记忆最近使用的:
  - UART 通道
  - 显示模式
  - 换行设置
- 手动发送、快捷指令、宏命令、定时发送、文件发送共用统一发送管线
- 增加轻量操作日志，记录发送来源、时间、结果

### 3.3 远程配置

- 通过 UDP 进行认证
- 读取设备完整配置并表单化展示
- 分类展示:
  - WiFi
  - Device
  - UART1
  - UART2
  - Network
  - LED
- 支持修改后保存到设备
- 支持重启设备
- 敏感字段默认脱敏显示

#### 3.3.1 Token 会话管理

- 用户不需要手动管理 token
- 认证成功后软件自动缓存 token
- 后续以下管理请求自动附加 token:
  - `CONFIG_GET`
  - `CONFIG_SET`
  - `SAVE`
  - `REBOOT`
  - `OTA`
- token 缓存按 `deviceIP` 维度管理
- 同时缓存最近一次成功认证的用户名和密码，用于自动重新认证
- 当出现以下情况时，自动重新认证一次并重试原请求一次:
  - `AUTH_FAIL`
  - token 无效
  - token 超时
  - 会话失效导致请求失败
- 由于固件端只允许一个有效 token，同一设备的 UDP 管理操作必须串行化
- 成功管理后应刷新本地活跃时间

#### 3.3.2 安全与可审计性

- 保存前显示配置 diff
- 本地记录管理操作日志:
  - 认证
  - 保存
  - 重启
  - OTA 触发
- 高风险操作必须显式确认:
  - `SAVE`
  - `REBOOT`
  - `OTA`
- 错误提示至少区分:
  - 网络超时
  - 认证失败
  - token 过期
  - 设备离线
  - 设备端命令失败

### 3.4 OTA 升级

- 输入 HTTPS 固件 URL
- 通过 UDP 管理协议触发 OTA
- 显示 OTA 触发状态

---

## 4. UI 界面规划

### 4.1 总体视觉方向

风格目标:

- 工业调试工具感
- 沉稳、克制、专业
- 信息密度高，但不拥挤
- 重点状态一眼可见

建议视觉关键词:

- graphite
- steel
- amber accent
- signal green
- warning red

建议色彩系统:

- 主背景: 深石墨灰或冷灰蓝
- 面板背景: 稍亮一层的中深灰
- 主文字: 偏暖白
- 次级文字: 雾灰
- 主强调色: 琥珀橙
- 成功状态: 绿色
- 警告状态: 橙黄色
- 危险状态: 红色
- 在线状态: 绿色小圆点
- 离线状态: 灰色或红色小圆点

建议字体方向:

- 中文: 适合工具型界面的现代无衬线
- 英文和数字: 更强调识别度的等宽或半等宽字体
- 终端区必须使用等宽字体

界面氛围要求:

- 不做花哨渐变大背景
- 不要消费类 App 那种圆润卡片感过强的设计
- 更偏“控制台 + 设备控制台”的质感

### 4.2 主窗口布局

建议使用三段式布局:

1. 顶部全局栏
2. 左侧设备导航栏
3. 右侧主工作区

示意结构:

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│ 顶部栏: 应用标题 | 当前设备 | 状态标签 | 全局操作                           │
├──────────────────────┬───────────────────────────────────────────────────────┤
│ 左侧设备栏           │ 右侧主工作区                                        │
│                      │                                                       │
│ 搜索 / 扫描 / 添加    │ Tab: 发现 | 终端 | 配置 | OTA                        │
│ 设备列表              │                                                       │
│ 在线状态              │ 当前 Tab 对应内容                                    │
│ 收藏/最近使用         │                                                       │
│                      │                                                       │
├──────────────────────┴───────────────────────────────────────────────────────┤
│ 底部状态栏: TCP 状态 | UDP 认证状态 | 设备 IP | 最后操作结果 | 时间          │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 4.3 顶部栏规划

顶部栏应承担“全局状态 + 关键操作入口”。

建议包含:

- 左侧:
  - 应用名 `Cloud UART Manager`
  - 当前版本号
- 中间:
  - 当前选中设备名称
  - 当前设备 IP
  - 在线/离线状态
  - 当前 UART 通道
- 右侧:
  - 扫描按钮
  - 手动添加设备
  - 打开设置
  - 导入/导出

建议状态标签:

- `Online`
- `Offline`
- `TCP Connected`
- `TCP Disconnected`
- `UDP Authenticated`
- `Token Expired`

视觉建议:

- 顶栏高度不要太高
- 用分隔线、状态胶囊和小图标来强化信息层级
- 重要状态放在设备名旁边，而不是藏在底部

### 4.4 左侧设备栏规划

左侧栏是“设备入口”和“工作上下文切换器”。

建议模块:

- 搜索框
- `扫描设备` 按钮
- `手动添加` 按钮
- 已保存设备分组
- 当前在线设备分组
- 最近使用设备分组

每个设备卡片显示:

- 设备名
- IP 地址
- 固件版本
- 在线状态点
- UART1/UART2 端口摘要

选中态要求:

- 背景高亮
- 左侧有强调色边条
- 同时在主工作区顶部同步显示当前设备信息

额外建议:

- 支持固定常用设备
- 支持手动备注
- 支持按名称/IP 搜索过滤

### 4.5 主工作区规划

主工作区建议用顶部 Tab 切换:

- `发现`
- `终端`
- `配置`
- `OTA`

Tab 风格建议:

- 不是浏览器式大标签
- 更像专业工具软件中的分段导航
- 当前 Tab 用强调色下划线或底部高亮条标识

#### 4.5.1 发现页

适合在未选中设备时作为默认页，也可在选中设备后查看网络扫描结果。

页面结构:

- 顶部操作区:
  - 扫描按钮
  - 扫描超时设置
  - 手动添加设备
- 中部结果区:
  - 设备卡片网格或列表
- 右侧或底部详情区:
  - 选中设备详细信息预览

卡片应展示:

- 设备名称
- IP
- 版本
- 端口
- 在线状态
- 一键进入终端/配置/OTA

#### 4.5.2 终端页

这是最高频页面，应优先优化效率和操作路径。

建议布局:

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│ 终端工具栏: UART 选择 | 连接/断开 | ASCII/HEX | 时间戳 | 自动滚动 | 清屏     │
├──────────────────────────────────────────────────────────────────────────────┤
│ 接收显示区                                                                  │
│                                                                              │
│ 等宽字体终端内容                                                             │
│                                                                              │
├──────────────────────────────────────────────────────────────────────────────┤
│ 快捷指令区: [AT] [RST] [STATUS] [PING] [+]                                   │
├──────────────────────────────────────────────────────────────────────────────┤
│ 发送区: 输入框 / HEX 输入 / 发送按钮 / 追加换行 / 重复发送                   │
├──────────────────────────────┬───────────────────────────────────────────────┤
│ 宏命令/定时发送              │ 文件发送 / 操作日志                           │
└──────────────────────────────┴───────────────────────────────────────────────┘
```

终端页重点:

- 接收区尽可能大
- 发送区始终固定在可见区域
- 快捷指令紧贴输入框，不要藏到二级弹窗
- 常用开关放在工具栏
- 危险发送或敏感命令可选确认

终端显示建议:

- 背景更深一点，强化“终端感”
- 收发可用不同颜色轻微区分
- HEX 模式下对字节分组显示
- 时间戳可使用较弱对比色，不抢主内容

#### 4.5.3 配置页

配置页建议不是一整张长表单，而是“分类导航 + 分组表单”。

建议布局:

```text
┌──────────────────────┬───────────────────────────────────────────────────────┐
│ 左侧分类导航         │ 右侧表单区                                            │
│                      │                                                       │
│ WiFi                 │ 当前分类配置项                                        │
│ Device               │                                                       │
│ UART1                │ 输入框 / 开关 / 下拉 / 提示文本                       │
│ UART2                │                                                       │
│ Network              │ 顶部: 读取 / 保存 / 重置 / 重启                       │
│ LED                  │ 底部: 变更摘要 / 风险提示                              │
└──────────────────────┴───────────────────────────────────────────────────────┘
```

交互建议:

- 顶部放 `读取配置`、`保存配置`、`重启设备`
- 未保存变更时明确标识
- 保存前弹出 diff 预览
- 密码类字段默认遮罩
- 对危险字段给说明文本

#### 4.5.4 OTA 页

OTA 页建议做得简洁但稳重，不要太复杂。

页面结构:

- 当前设备信息
- 固件 URL 输入框
- URL 校验提示
- `开始 OTA` 按钮
- 风险提示区
- 最近 OTA 操作记录

交互建议:

- 只接受 `https://`
- 开始前确认
- 触发成功后明确显示“已开始，设备将自行下载升级”
- 若失败，显示失败原因类别

### 4.6 底部状态栏规划

底部状态栏用于“持续可见的系统状态”。

建议字段:

- 当前设备名
- 当前设备 IP
- TCP 状态
- UDP 认证状态
- 当前 token 状态
- 最后一条操作结果
- 当前时间

建议规则:

- 成功消息停留较短
- 错误消息停留更久
- 高风险操作结果同时写入操作日志

### 4.7 弹窗与侧边面板规划

建议使用两类辅助容器:

- 模态弹窗
- 右侧抽屉面板

适合用弹窗的操作:

- 登录认证
- 保存前 diff 预览
- OTA 确认
- 重启确认
- 删除快捷指令确认

适合用抽屉面板的内容:

- 快捷指令编辑器
- 宏命令管理
- 操作日志查看
- 设备详情预览

原则:

- 高频编辑用抽屉
- 高风险确认用弹窗

---

## 5. 架构设计

### 5.1 项目结构

```text
tools/host_app/
├─ build/
├─ frontend/
│  ├─ src/
│  │  ├─ App.vue
│  │  ├─ main.ts
│  │  ├─ assets/
│  │  │  └─ styles/
│  │  │     └─ main.css
│  │  ├─ components/
│  │  │  ├─ layout/
│  │  │  │  ├─ AppHeader.vue
│  │  │  │  ├─ AppSidebar.vue
│  │  │  │  └─ AppMain.vue
│  │  │  ├─ discovery/
│  │  │  │  ├─ DeviceCard.vue
│  │  │  │  ├─ DeviceList.vue
│  │  │  │  └─ ScanButton.vue
│  │  │  ├─ terminal/
│  │  │  │  ├─ TerminalView.vue
│  │  │  │  ├─ TerminalDisplay.vue
│  │  │  │  ├─ TerminalInput.vue
│  │  │  │  ├─ MacroPanel.vue
│  │  │  │  ├─ QuickCommandPanel.vue
│  │  │  │  ├─ QuickCommandEditor.vue
│  │  │  │  ├─ TimedSender.vue
│  │  │  │  ├─ FileTransfer.vue
│  │  │  │  └─ OperationLogPanel.vue
│  │  │  ├─ config/
│  │  │  │  ├─ ConfigView.vue
│  │  │  │  ├─ WifiConfig.vue
│  │  │  │  ├─ UartConfig.vue
│  │  │  │  ├─ NetworkConfig.vue
│  │  │  │  ├─ DeviceConfig.vue
│  │  │  │  ├─ LedConfig.vue
│  │  │  │  └─ ConfigDiffDialog.vue
│  │  │  └─ ota/
│  │  │     └─ OtaView.vue
│  │  ├─ composables/
│  │  │  ├─ useDevice.ts
│  │  │  ├─ useTerminal.ts
│  │  │  └─ useConfig.ts
│  │  ├─ stores/
│  │  │  ├─ device.ts
│  │  │  └─ settings.ts
│  │  ├─ types/
│  │  │  ├─ device.ts
│  │  │  ├─ config.ts
│  │  │  └─ terminal.ts
│  │  └─ utils/
│  │     └─ hex.ts
│  ├─ index.html
│  ├─ package.json
│  ├─ tsconfig.json
│  └─ vite.config.ts
├─ internal/
│  ├─ discovery/
│  │  └─ discovery.go
│  ├─ management/
│  │  └─ management.go
│  ├─ terminal/
│  │  └─ terminal.go
│  ├─ config/
│  │  └─ config.go
│  └─ protocol/
│     └─ protocol.go
├─ app.go
├─ main.go
├─ wails.json
├─ go.mod
└─ go.sum
```

### 5.2 Go Backend - Wails Bindings

```go
type App struct { ... }

// Discovery
func (a *App) ScanDevices(timeoutMs int) ([]DeviceInfo, error)
func (a *App) AddDevice(ip string) (*DeviceInfo, error)

// Management
func (a *App) AuthDevice(deviceIP string, udpPort int, user, pass string) (string, error)
func (a *App) GetConfig(deviceIP string, udpPort int, token string) (map[string]string, error)
func (a *App) SetConfig(deviceIP string, udpPort int, token, key, value string) error
func (a *App) SaveConfig(deviceIP string, udpPort int, token string) error
func (a *App) RebootDevice(deviceIP string, udpPort int, token string) error
func (a *App) TriggerOTA(deviceIP string, udpPort int, token, url string) error

// Terminal
func (a *App) ConnectTerminal(deviceIP string, port int) error
func (a *App) DisconnectTerminal() error
func (a *App) SendData(data []byte) error

// Local
func (a *App) LoadSettings() (*AppSettings, error)
func (a *App) SaveSettings(settings AppSettings) error
```

### 5.3 数据流

#### Discovery Flow

```text
Frontend -> ScanDevices() -> Go UDP broadcast CLOUD_UART_DISCOVER
         -> []DeviceInfo <- parse CLOUD_UART_RESPONSE
```

#### Terminal Flow

```text
Frontend -> ConnectTerminal(ip, port) -> Go TCP connect
Frontend -> SendData(bytes)           -> Go TCP write
Frontend <- Event "terminal:data"     <- Go TCP read loop
Frontend -> DisconnectTerminal()      -> Go TCP close
```

#### Config Flow

```text
Frontend -> ensureAuth(device) -> AuthDevice() if needed -> token
Frontend -> withDeviceToken(...) -> GetConfig / SetConfig / Save / Reboot / OTA
Frontend -> on token failure -> re-auth once -> retry once
```

### 5.4 关键类型

```go
type DeviceInfo struct {
    Name     string `json:"name"`
    IP       string `json:"ip"`
    Version  string `json:"version"`
    TCP1Port int    `json:"tcp1Port"`
    TCP2Port int    `json:"tcp2Port"`
    Online   bool   `json:"online"`
}

type AppSettings struct {
    SavedDevices           []SavedDevice                  `json:"savedDevices"`
    LastAuth               map[string]AuthInfo           `json:"lastAuth"`
    QuickCommands          []QuickCommand                `json:"quickCommands"`
    DeviceTerminalSettings []DeviceScopedTerminalSettings `json:"deviceTerminalSettings"`
    OperationLogs          []OperationLogEntry           `json:"operationLogs"`
}

type SavedDevice struct {
    Name string `json:"name"`
    IP   string `json:"ip"`
}

type AuthInfo struct {
    User     string `json:"user"`
    Password string `json:"password"`
}

type QuickCommand struct {
    ID                string `json:"id"`
    Name              string `json:"name"`
    Content           string `json:"content"`
    Mode              string `json:"mode"` // text | hex
    AppendNewline     bool   `json:"appendNewline"`
    ConfirmBeforeSend bool   `json:"confirmBeforeSend"`
    Hotkey            string `json:"hotkey,omitempty"`
    DeviceIP          string `json:"deviceIP,omitempty"`
}

type DeviceScopedTerminalSettings struct {
    DeviceIP      string `json:"deviceIP"`
    PreferredUART string `json:"preferredUART"`
    DisplayMode   string `json:"displayMode"` // ascii | hex
    AppendNewline bool   `json:"appendNewline"`
    AutoReconnect bool   `json:"autoReconnect"`
}

type OperationLogEntry struct {
    ID        string `json:"id"`
    DeviceIP  string `json:"deviceIP"`
    Category  string `json:"category"` // terminal | auth | config | ota | system
    Action    string `json:"action"`
    Status    string `json:"status"`   // success | fail | info
    Message   string `json:"message"`
    CreatedAt string `json:"createdAt"`
}
```

### 5.5 前端状态管理

`deviceStore`

- `devices: DeviceInfo[]`
- `selectedDevice: DeviceInfo | null`
- `authTokens: Map<string, string>`
- `authState: Map<string, { token: string; user: string; lastActiveAt: number }>`
- `scanDevices()`
- `selectDevice()`
- `addDevice()`
- `ensureAuth(device)`
- `clearAuth(deviceIP)`
- `withDeviceToken(device, action)`

`settingsStore`

- `savedDevices`
- `terminalSettings`
- `deviceTerminalSettings`
- `macros`
- `quickCommands`
- `operationLogs`
- `load()`
- `save()`

### 5.6 页面切换

不需要 `vue-router`，使用简单 Tab + 条件渲染即可。

| 页面 | 触发方式 |
|---|---|
| 设备发现 | 默认页或未选中设备 |
| 串口终端 | 选中设备后点击“终端” |
| 远程配置 | 选中设备后点击“配置” |
| OTA 升级 | 选中设备后点击“OTA” |

### 5.7 横切服务建议

- 按设备维度的 UDP 管理请求队列
- 统一的终端发送服务
- 轻量本地操作日志服务
- token 默认只保存在内存
- 用户名密码仅在用户显式选择后才持久化

---

## 6. 依赖建议

### Go

- `github.com/wailsapp/wails/v3`
- `net`
- `encoding/hex`
- `encoding/json`
- `os`
- `path/filepath`
- `sync`
- `time`

### Frontend

- `vue`
- `pinia`
- `@wailsio/runtime` 或模板对应运行时包
- `xterm`
- `xterm-addon-fit`
- `lucide-vue-next`

---

## 7. 实施顺序

### Phase 1: Project Scaffold

1. 初始化 Wails v3 项目
2. 选择 Vue 3 + TypeScript 模板
3. 确认可编译运行
4. 搭建目录结构

### Phase 2: Go Backend - Protocol Layer

1. `internal/protocol/` 定义协议常量和解析函数
2. `internal/discovery/` 实现 UDP 发现
3. `internal/management/` 实现 UDP 认证、配置、OTA、重启
4. `internal/terminal/` 实现 TCP 终端连接
5. `internal/config/` 实现本地 JSON 配置持久化

### Phase 3: Go Backend - Wails Bindings

1. 在 `app.go` 中绑定全部能力
2. 用 Wails Events 把终端数据推到前端
3. 统一错误处理

### Phase 4: Frontend - Layout & Discovery

1. 搭建整体布局
2. 实现设备发现页
3. 建立 Pinia store

### Phase 5: Frontend - Serial Terminal

1. 集成 `xterm.js`
2. 实现文本/HEX 发送
3. 实现显示设置和自动滚动
4. 实现定时发送
5. 实现宏命令
6. 实现快捷指令面板与编辑器
7. 实现文件发送
8. 加入统一发送管线与可选自动重连

### Phase 6: Frontend - Remote Config

1. 实现认证对话框
2. 实现配置读取与表单编辑
3. 实现本地 token 缓存
4. 实现自动附加 token
5. 实现 token 失效后的自动 re-auth + retry once
6. 实现保存和重启确认流程
7. 加入配置 diff 预览、管理队列、操作日志

### Phase 7: Frontend - OTA

1. 实现 URL 输入
2. 触发 OTA
3. 显示状态反馈

### Phase 8: Polish

1. 持久化设备列表、终端偏好、宏命令、快捷指令、最近认证信息
2. 增强状态栏和错误提示
3. 打包 Windows 可执行文件
4. 增加已保存设备、快捷指令、宏命令的导入导出

---

## 8. 设计原则

- Go 层只负责协议通信和本地数据持久化，不承担 UI 逻辑
- Vue 层负责状态与界面，通过 Wails binding 调用 Go
- 终端数据使用 Wails Events 推送，避免轮询
- UDP 管理请求必须通过统一会话层封装 token 处理
- 本地配置存放在 `%APPDATA%/cloud-uart-manager/`
- UI 风格应简洁、稳定、偏工业工具风

### 8.1 Token 规则

- 用户只输入用户名和密码，不直接接触 token
- token 会话对用户透明
- 所有 UDP 管理操作必须走统一 `withDeviceToken(...)`
- 同一设备上的管理操作要避免并发

### 8.2 快捷指令规则

- 快捷指令是“轻量、一键操作”能力
- 与宏命令区分:
  - 宏命令偏可编辑、复杂、长内容
  - 快捷指令偏常用、短小、一步触发
- 常用快捷指令应放在输入区附近

### 8.3 设置作用域规则

- 支持全局作用域和设备作用域两套设置
- 设备作用域特别适合:
  - UART 偏好
  - 快捷指令
  - 显示模式
  - 换行行为
- 设备级设置优先覆盖全局设置

### 8.4 安全规则

- 高风险操作必须显式确认
- 敏感数据默认最小持久化
- `token` 视为内存中的会话状态
- 保存凭据必须由用户显式选择启用

### 8.5 反馈规则

- 当前设备在线状态、终端连接状态、UDP 认证状态始终可见
- 错误提示要明确说明类别
- 长耗时和高风险操作同时写入状态栏和操作日志
