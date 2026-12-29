#pragma once

/**
 * @file drv_button.h
 * @brief 单路 GPIO 用户按键驱动（轮询 + 软件消抖）
 *
 * 用法：初始化后主循环以固定节拍调用 drv_button_poll(now_ms)，
 * 返回 PRESSED / RELEASED 边沿事件，无事件返回 NONE。
 */

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 按键事件 */
typedef enum {
    DRV_BUTTON_EVT_NONE = 0,
    DRV_BUTTON_EVT_PRESSED,
    DRV_BUTTON_EVT_RELEASED,
} drv_button_event_t;

/**
 * @brief 初始化按键 GPIO（输入 + 内部上拉/下拉）
 * @param gpio_num     GPIO 编号
 * @param active_level 按下时的电平：0=低有效（启用内部上拉），1=高有效（启用内部下拉）
 * @param debounce_ms  消抖稳定时长，需 >= 1
 * @return ESP_OK 成功
 */
esp_err_t drv_button_init(int gpio_num, int active_level, uint32_t debounce_ms);

/**
 * @brief 轮询按键并推进消抖状态
 * @param now_ms 当前毫秒时基（单调递增即可）
 * @return 消抖确认后产生的边沿事件
 */
drv_button_event_t drv_button_poll(uint32_t now_ms);

#ifdef __cplusplus
}
#endif