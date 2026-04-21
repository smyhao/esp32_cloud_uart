/**
 * @file app_target_ctrl.h
 * @brief 目标设备控制接口
 *
 * 通过 GPIO 控制外部目标芯片的复位和 Boot 引脚，
 * 实现远程复位和进入 Bootloader 模式的功能。
 * 适用于 ESP32 等需要通过 GPIO 控制的芯片烧录场景。
 */

#pragma once

#include "esp_err.h"

/**
 * @brief 初始化目标设备控制引脚
 *
 * 配置 RESET 和 BOOT 引脚为开漏输出，默认上拉。
 * 若配置中禁用了目标控制，则不进行 GPIO 配置。
 * @return ESP_OK 成功
 */
esp_err_t app_target_ctrl_init(void);

/**
 * @brief 复位目标设备
 *
 * 拉低 RESET 引脚 100ms 后释放，产生复位脉冲。
 */
void target_reset(void);

/**
 * @brief 使目标设备进入 Bootloader 模式
 *
 * 先拉低 BOOT 引脚，然后拉低 RESET 产生复位，
 * 释放 RESET 后延时再释放 BOOT，使目标芯片进入下载模式。
 */
void target_enter_bootloader(void);
