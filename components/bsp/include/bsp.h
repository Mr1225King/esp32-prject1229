#pragma once

/**
 * @file bsp.h
 * @brief 板级支持包接口
 *
 * 所有板型差异（引脚、有效电平、外设型号）只允许出现在 bsp 内。
 * 业务与驱动代码通过 board_pins.h 的宏或 drv_xxx / audio_hal 接口获取硬件信息。
 */

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 板级初始化（当前仅打印板型/芯片信息，后续可扩展电源、IO 扩展芯片等）
 * @return ESP_OK 成功
 */
esp_err_t bsp_init(void);

/**
 * @brief 获取板型名称（Kconfig PROJ_BOARD_NAME）
 */
const char *bsp_get_name(void);

#ifdef __cplusplus
}
#endif