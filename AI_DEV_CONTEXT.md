# AI Dev Context

## 1. Purpose

This repository is an `ESP-IDF` project for an `ESP32-S3` based remote UART module.

Primary goals:

- expose `UART1` and `UART2` over the network via `TCP`
- keep `UART0` as the local maintenance / CLI port
- support triple fast power-cycle to enter config mode
- persist configuration in `NVS`
- support `HTTPS OTA`
- support a configurable `WS2812` status LED

This file is intended for future AI agents or coding assistants so they can understand the project quickly and make safe changes.

## 2. Source Of Truth

When documentation and code differ, trust the code first.

Recommended reading order:

1. `main/main.c`
2. `components/cloud_uart_core/app_config/app_main.h`
3. `components/cloud_uart_core/app_config/app_config.h`
4. `components/cloud_uart_core/app_cli/app_cli.c`
5. individual modules under `components/cloud_uart_core/`

Other docs:

- `README.md`
  - short GitHub-facing overview
- `USER_MANUAL.md`
  - user-facing operation manual
- `promptA.md`
  - original design/task brief, useful for intent, but not always equal to current implementation

## 3. Build Environment

- framework: `ESP-IDF v5.5.x`
- target: `esp32s3`
- partition table: `partitions_esp32s3_16Mb.csv`

Typical commands:

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```

Note:

- some environments may block `idf.py` or PowerShell `export.ps1`
- if build cannot be executed, prefer static inspection and leave that clearly stated

## 4. Project Layout

```text
main/
  main.c
components/
  cloud_uart_core/
    CMakeLists.txt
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

The project uses a single component root: `components/cloud_uart_core/`.

## 5. Current Architecture

### 5.1 Boot Flow

High-level sequence in `main/main.c`:

1. initialize `NVS`
2. load config into global `g_config`
3. initialize status LED
4. initialize OTA state handling
5. initialize boot mode detection
6. start CLI
7. if boot mode is config/safe, stop there
8. initialize Wi-Fi and connect
9. initialize UART service
10. initialize TCP service
11. initialize UDP discovery
12. initialize target control

### 5.2 Global State

Global config instance:

- `g_config`
- declared in `app_main.h`
- defined in `main/main.c`

Many modules read `g_config` directly.

### 5.3 Mode Model

Boot modes are defined in `app_boot_mode.h`:

- `APP_MODE_NORMAL`
- `APP_MODE_CONFIG`
- `APP_MODE_SAFE`

Current behavior:

- normal mode starts network/UART services
- config mode keeps CLI available for recovery/configuration
- safe mode is limited-maintenance mode when low-level init fails

## 6. Module Responsibilities

### 6.1 `app_config`

Files:

- `app_config/app_config.h`
- `app_config/app_config.c`
- `app_config/app_main.h`

Responsibilities:

- define `app_config_t`
- hold default values
- load/save/reset config in `NVS`
- define hardware/resource macros in `app_main.h`

Important note:

- configuration is intentionally centralized here
- do not scatter direct `NVS` read/write logic into unrelated modules unless there is a strong reason

### 6.2 `app_boot_mode`

Files:

- `app_boot_mode/app_boot_mode.h`
- `app_boot_mode/app_boot_mode.c`

Responsibilities:

- count fast reboots using `NVS`
- enter config mode after triple fast power-cycle
- clear boot counter after stable runtime timeout

Current implementation detail:

- boot counter is written early
- after about `8 seconds`, a timer callback clears the counter

Be careful:

- `NVS commit` can cause short runtime stalls
- if making this more robust, consider moving flash writes out of timer callback context

### 6.3 `app_cli`

Files:

- `app_cli/app_cli.h`
- `app_cli/app_cli.c`

Responsibilities:

- UART0-based command interface
- runtime config editing
- LED test/calibration commands
- OTA trigger command

Current style:

- command registration is centralized in `register_commands()`
- parsing is intentionally simple and explicit

### 6.4 `app_wifi`

Files:

- `app_wifi/app_wifi.h`
- `app_wifi/app_wifi.c`

Responsibilities:

- STA mode Wi-Fi init/connect
- event handling
- reconnect timer
- IP query
- LED state updates on connect/disconnect

Current behavior:

- reconnect uses an `esp_timer` instead of blocking inside event callbacks
- green LED means logical Wi-Fi connected
- red LED means logical Wi-Fi disconnected

### 6.5 `app_uart_srv`

Files:

- `app_uart_srv/app_uart_srv.h`
- `app_uart_srv/app_uart_srv.c`

Responsibilities:

- initialize UART1/UART2
- create RX/TX tasks
- bridge UART data via ring buffers / queues

This module is part of the data path and should be treated carefully for latency and memory behavior.

### 6.6 `app_tcp_srv`

Files:

- `app_tcp_srv/app_tcp_srv.h`
- `app_tcp_srv/app_tcp_srv.c`

Responsibilities:

- listen on TCP ports for UART1/UART2
- accept a client
- move data between socket and UART service

Current design assumptions:

- one active client per UART channel
- `TCP` is the primary transport for serial access

### 6.7 `app_udp_discovery`

Files:

- `app_udp_discovery/app_udp_discovery.h`
- `app_udp_discovery/app_udp_discovery.c`

Responsibilities:

- answer LAN discovery packets
- return basic metadata like device name, IP, version, and ports
- provide authenticated remote management (config get/set, OTA, save, reboot)

Discovery protocol (unchanged):

- request: `CLOUD_UART_DISCOVER`
- response starts with: `CLOUD_UART_RESPONSE`

Management protocol (all on same UDP port):

1. Auth: `CLOUD_UART_AUTH|user=<user>|pass=<pass>` → `CLOUD_UART_AUTH_OK|token=<hex>` or `CLOUD_UART_AUTH_FAIL`
2. Config get: `CLOUD_UART_CONFIG_GET|token=<token>` → `CLOUD_UART_OK|key=value|...`
3. Config set: `CLOUD_UART_CONFIG_SET|token=<token>|key=<key>|value=<value>` → `CLOUD_UART_OK` or `CLOUD_UART_FAIL`
4. OTA: `CLOUD_UART_OTA|token=<token>|url=<https-url>` → `CLOUD_UART_OTA_STARTING` or `CLOUD_UART_FAIL`
5. Save: `CLOUD_UART_SAVE|token=<token>` → `CLOUD_UART_OK` or `CLOUD_UART_FAIL`
6. Reboot: `CLOUD_UART_REBOOT|token=<token>` → `CLOUD_UART_OK`

Session management:

- single session token in static memory
- generated with `esp_fill_random()`
- expires after 5 minutes of inactivity
- only one active session at a time

### 6.8 `app_target_ctrl`

Files:

- `app_target_ctrl/app_target_ctrl.h`
- `app_target_ctrl/app_target_ctrl.c`

Responsibilities:

- reserved GPIO control for external target board reset/boot
- foundation for future remote flashing support

Current state:

- basic GPIO control exists
- future flashing workflows still need higher-level coordination/tooling

### 6.9 `app_ota`

Files:

- `app_ota/app_ota.h`
- `app_ota/app_ota.c`

Responsibilities:

- validate current running OTA image if needed
- perform OTA from an `HTTPS` URL

Current behavior:

- OTA requires Wi-Fi already connected
- only `HTTPS` is accepted
- implementation uses `esp_https_ota`

### 6.10 `app_status_led`

Files:

- `app_status_led/app_status_led.h`
- `app_status_led/app_status_led.c`
- `app_status_led/ws2812_encoder.h`
- `app_status_led/ws2812_encoder.c`

Responsibilities:

- drive a single WS2812 LED using `RMT`
- provide logical status colors
- provide raw RGB test interface
- support configurable channel order

Important details:

- access is protected with a mutex
- color order is configurable through `status_led_order`
- raw testing is available via CLI commands

## 7. Configuration Model

Main config struct: `app_config_t`

Important persisted fields include:

- Wi-Fi:
  - `wifi_ssid`
  - `wifi_password`
  - `wifi_dhcp_enable`
  - `wifi_static_ip`
  - `wifi_gateway`
  - `wifi_netmask`
- device:
  - `device_name`
  - `admin_token`
  - `admin_user`
  - `admin_password`
- UART:
  - `uart1_baud`
  - `uart1_data_bits`
  - `uart1_stop_bits`
  - `uart1_parity`
  - `uart2_baud`
  - `uart2_data_bits`
  - `uart2_stop_bits`
  - `uart2_parity`
- network services:
  - `tcp_port_uart1`
  - `tcp_port_uart2`
  - `udp_port`
  - `udp_discovery_enable`
  - `target_ctrl_enable`
- status LED:
  - `status_led_enable`
  - `status_led_gpio`
  - `status_led_brightness`
  - `status_led_order`

Defaults are defined in `app_config.h`.

## 8. Hardware Defaults

Defined in `app_config/app_main.h`:

- `UART1 TX/RX`: `GPIO4 / GPIO5`
- `UART2 TX/RX`: `GPIO6 / GPIO7`
- `TARGET RESET`: `GPIO12`
- `TARGET BOOT`: `GPIO13`

Default status LED config:

- GPIO: `21`
- brightness: `48`
- order: `GRB`

Assumption:

- `UART0` is reserved for maintenance/logging/CLI

## 9. CLI Surface

CLI commands are mode-restricted:

- **NORMAL mode**: only read-only commands are registered
- **CONFIG / SAFE mode**: all commands are registered

Read-only commands (all modes):

- `help`
- `show`
- `ip`

Modify commands (config / safe mode only):

- config and maintenance:
  - `save`
  - `reboot`
  - `factory_reset`
- Wi-Fi:
  - `wifi.ssid`
  - `wifi.pass`
  - `wifi.mode`
  - `wifi.ip`
  - `wifi.mask`
  - `wifi.gw`
- UART:
  - `uart1.baud`
  - `uart2.baud`
- device:
  - `device.name`
  - `token`
  - `admin.user`
  - `admin.pass`
- LED:
  - `led.enable`
  - `led.gpio`
  - `led.brightness`
  - `led.order`
  - `led.test`
  - `led.rgb`
- OTA:
  - `ota <https-url>`

When adding new runtime configuration, update:

1. `app_config_t`
2. load/save logic in `app_config.c`
3. `show` output
4. CLI setter command if runtime configurable
5. decide whether the command is read-only or modify, place it in the correct array in `register_commands()`
6. user docs if it affects operation

## 10. Status LED Logic

Logical meanings:

- config mode: yellow
- Wi-Fi disconnected: red
- Wi-Fi connected: green
- OTA in progress: blue-ish
- OTA success: white
- error: magenta

Important caveat:

- logical color and actual displayed color can differ if LED order is wrong
- use `led.rgb` and `led.order` before assuming Wi-Fi logic is broken

## 11. OTA Notes

Current OTA implementation status:

- working `HTTPS` OTA path exists
- image URL is provided from CLI
- certificate bundle is used

Current limitations:

- no dedicated OTA management service/API beyond CLI
- no richer progress reporting
- no custom auth/download policy

## 12. Known Constraints And Risks

### 12.1 Build Execution In Restricted Environments

Some agent environments may fail to run:

- `idf.py`
- `export.ps1`
- outbound network access

If so:

- do static review
- keep changes minimal and explicit
- tell the user build verification could not be completed

### 12.2 Encoding / Console Display

Some Windows terminals may display Chinese Markdown as mojibake if code page is wrong.

This does not necessarily mean the file content itself is corrupt.

### 12.3 Boot Counter Clear Path

The current boot counter clear behavior writes `NVS` after stable runtime timeout.

This can introduce a brief stall because flash write is involved.

### 12.4 Single-LED Status Is Limited

The LED is only one WS2812 pixel.

It is useful for simple state indication, but it is not a reliable diagnostic source unless logs agree with it.

## 13. Recommended Development Rules For Future AI

### 13.1 Before Changing Code

- inspect `main/main.c`
- inspect the target module
- inspect `app_config.h` if config is involved
- inspect `app_cli.c` if runtime user control is involved

### 13.2 When Adding A Feature

Prefer this order:

1. config model
2. module API
3. module implementation
4. CLI integration if user-facing
5. docs

### 13.3 When Changing Runtime Behavior

Check whether you also need to update:

- status LED logic
- `show` output
- `USER_MANUAL.md`
- `README.md`

### 13.4 When Debugging “Wrong Color” Reports

Check in this order:

1. logs
2. `app_status_led` logical status
3. `led.rgb` raw tests
4. `led.order`

Do not assume the Wi-Fi state machine is wrong only because the displayed color looks wrong.

### 13.5 When Debugging Wi-Fi Problems

Check:

1. `show`
2. `ip`
3. Wi-Fi event logs
4. whether the device is in config mode
5. whether a static IP configuration is malformed

## 14. Good Next-Step Extension Areas

Realistic future work:

- richer target flashing workflow
- management socket or HTTP API
- Web UI or SoftAP provisioning
- BLE provisioning
- multi-client monitor mode
- RFC2217 support
- OTA auth/signature policy
- better reconnect status indication

## 15. Quick Handoff Summary

If another AI has only one minute, tell it this:

- This is an `ESP32-S3` remote UART server built on `ESP-IDF`.
- `UART1` and `UART2` are exposed over `TCP`; `UART0` is the maintenance CLI.
- Config is centralized in `app_config`.
- Boot mode logic is in `app_boot_mode`.
- OTA is implemented with `esp_https_ota`.
- Status LED is a WS2812 driven by RMT and supports configurable RGB order.
- The safest way to extend the project is to modify config, module, CLI, and docs together.
