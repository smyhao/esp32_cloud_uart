# Cloud UART Host App

面向 ESP32-S3 Cloud UART 的 Windows 桌面上位机（Wails v3 + Go + Vue 3）。

已实现主流程：

- UDP 设备发现（广播扫描 + 手动添加 IP）
- TCP 终端（UART1/UART2，ASCII/HEX 收发，定时发送，快捷指令）
- UDP 管理（认证、配置读写、保存、重启、OTA 触发）
- 本地设置持久化（设备列表、认证信息、快捷指令、操作日志）

## 目录

```text
tools/host_app/
├─ app.go
├─ main.go
├─ go.mod
├─ wails.json
├─ internal/
│  ├─ config/
│  ├─ discovery/
│  ├─ management/
│  ├─ model/
│  ├─ protocol/
│  └─ terminal/
└─ frontend/
   ├─ package.json
   ├─ vite.config.ts
   └─ src/
```

## 桌面联机版（推荐）

### 1) 安装前置环境

- Go: `1.25+`
- Node.js: `20+`（本项目已用 `v24` 验证）
- Wails v3 CLI:

```bash
go install github.com/wailsapp/wails/v3/cmd/wails3@latest
```

### 2) 启动开发模式

在 `tools/host_app` 目录执行：

```bash
wails3 task bootstrap
wails3 dev
```

这会同时启动：

- 前端资源构建（`frontend/dist`）
- Go 后端服务（`App` 服务绑定）
- 桌面窗口（可直接联机设备）

说明：`wails3 dev` 在 v3 会提示它是 `wails3 task dev` 的别名，这是正常行为。

如果出现 `missing go.sum entry`、`unable to access github.com` 这类依赖下载错误，先执行：

```bash
go env -w GOPROXY=https://goproxy.cn,direct
go env -w GOSUMDB=sum.golang.google.cn
wails3 task bootstrap
```

### 3) 打包 Windows 可执行文件

```bash
wails3 build
```

如果你用本项目自带 Task 打包（推荐），会自动做两件事：

- 使用 `-H=windowsgui` 构建，运行时不弹出 CMD 窗口
- 若存在 `build/windows/icon.ico`，自动结合 `build/windows/app.manifest` 生成 `resource_windows_amd64.syso` 注入图标

```bash
wails3 task build
```

## 仅前端预览（不联机）

```bash
cd tools/host_app/frontend
npm install
npm run dev
```

说明：该模式没有 Wails 后端，设备扫描/连接会提示“后端未连接”。

## 已暴露的后端方法

- `ScanDevices`
- `AddDevice`
- `AuthDevice`
- `GetConfig`
- `SetConfig`
- `SaveConfig`
- `RebootDevice`
- `TriggerOTA`
- `ConnectTerminal`
- `DisconnectTerminal`
- `SendData`
- `LoadSettings`
- `SaveSettings`

## 本地配置路径

- Windows: `%APPDATA%/cloud-uart-manager/settings.json`
