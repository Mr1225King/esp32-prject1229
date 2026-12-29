#pragma once

/**
 * @file board_pins.h
 * @brief 引脚定义集中处：全部来自 Kconfig，禁止在驱动/业务中写死魔数
 *
 * 数值默认值均为拟定项（见 Agent.md ⚠️ 与 Kconfig 提示），硬件确认后只改
 * menuconfig 或本文件映射即可，业务代码不动。
 */

#include "sdkconfig.h"

/* 状态指示 LED */
#define BOARD_PIN_STATUS_LED            CONFIG_PROJ_STATUS_LED_GPIO
#define BOARD_STATUS_LED_ACTIVE_LEVEL   CONFIG_PROJ_STATUS_LED_ACTIVE_LEVEL

/* 用户按键 */
#define BOARD_PIN_USER_BUTTON           CONFIG_PROJ_USER_BUTTON_GPIO
#define BOARD_USER_BUTTON_ACTIVE_LEVEL  CONFIG_PROJ_USER_BUTTON_ACTIVE_LEVEL
#define BOARD_USER_BUTTON_DEBOUNCE_MS   CONFIG_PROJ_USER_BUTTON_DEBOUNCE_MS

/* 麦克风 I2S（ESP32 为 master，mic 数据输入） */
#define BOARD_PIN_MIC_BCLK              CONFIG_PROJ_MIC_I2S_BCLK_GPIO
#define BOARD_PIN_MIC_WS                CONFIG_PROJ_MIC_I2S_WS_GPIO
#define BOARD_PIN_MIC_DIN               CONFIG_PROJ_MIC_I2S_DIN_GPIO

/* 功放 I2S（ESP32 为 master，输出给功放） */
#define BOARD_PIN_SPK_BCLK              CONFIG_PROJ_SPK_I2S_BCLK_GPIO
#define BOARD_PIN_SPK_WS                CONFIG_PROJ_SPK_I2S_WS_GPIO
#define BOARD_PIN_SPK_DOUT              CONFIG_PROJ_SPK_I2S_DOUT_GPIO