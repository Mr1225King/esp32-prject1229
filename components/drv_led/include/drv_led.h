#pragma once

/**
 * @file drv_led.h
 * @brief 单路 GPIO 状态指示灯驱动（非阻塞闪烁）
 *
 * 用法：drv_led_init() 后调用 drv_led_set_pattern() 切换模式，
 * 主循环周期性调用 drv_led_service(now_ms) 推进闪烁相位。
 */

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** LED 显示模式 */
typedef enum {
    DRV_LED_OFF = 0,      /**< 常灭 */
    DRV_LED_ON,           /**< 常亮 */
    DRV_LED_BLINK_SLOW,   /**< 500 ms 翻转一次（空闲） */
    DRV_LED_BLINK_FAST,   /**< 100 ms 翻转一次（回放） */
    DRV_LED_BLINK_RAPID,  /**< 50 ms 翻转一次（错误） */
} drv_led_pattern_t;

/**
 * @brief 初始化 LED GPIO 为输出
 * @param gpio_num     GPIO 编号
 * @param active_level 点亮电平：1=高电平点亮，0=低电平点亮
 * @return ESP_OK 成功
 */
esp_err_t drv_led_init(int gpio_num, int active_level);

/**
 * @brief 设置显示模式（立即生效）
 * @param pattern 模式
 * @return ESP_OK 成功；未初始化返回 ESP_ERR_INVALID_STATE
 */
esp_err_t drv_led_set_pattern(drv_led_pattern_t pattern);

/**
 * @brief 推进闪烁相位，主循环周期调用；非阻塞
 * @param now_ms 当前毫秒时基（单调递增即可，允许回绕）
 */
void drv_led_service(uint32_t now_ms);

#ifdef __cplusplus
}
#endif