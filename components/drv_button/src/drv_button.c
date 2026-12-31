#include "drv_button.h"

#include <stdbool.h>
#include "driver/gpio.h"
#include "soc/soc_caps.h"

static int s_gpio = -1;
static int s_active_level = 0;
static uint32_t s_debounce_ms = 30;
static bool s_pressed;           /* 消抖后稳定状态 */
static bool s_has_candidate;     /* 是否存在待确认的新电平 */
static bool s_candidate_pressed; /* 待确认的新状态 */
static uint32_t s_candidate_since_ms;

static bool s_read_pressed(void)
{
    int level = gpio_get_level((gpio_num_t)s_gpio);
    return level == s_active_level;
}

esp_err_t drv_button_init(int gpio_num, int active_level, uint32_t debounce_ms)
{
    if (gpio_num < 0 || gpio_num >= SOC_GPIO_PIN_COUNT || debounce_ms == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << gpio_num,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = (active_level == 0) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = (active_level != 0) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    s_gpio = gpio_num;
    s_active_level = active_level ? 1 : 0;
    s_debounce_ms = debounce_ms;
    s_pressed = s_read_pressed();
    s_has_candidate = false;
    s_candidate_pressed = s_pressed;
    s_candidate_since_ms = 0;
    return ESP_OK;
}

drv_button_event_t drv_button_poll(uint32_t now_ms)
{
    if (s_gpio < 0) {
        return DRV_BUTTON_EVT_NONE;
    }

    bool raw_pressed = s_read_pressed();
    if (raw_pressed == s_pressed) {
        /* 已回到稳定态，丢弃未完成的候选变化 */
        s_has_candidate = false;
        return DRV_BUTTON_EVT_NONE;
    }

    if (!s_has_candidate || raw_pressed != s_candidate_pressed) {
        s_has_candidate = true;
        s_candidate_pressed = raw_pressed;
        s_candidate_since_ms = now_ms;
        return DRV_BUTTON_EVT_NONE;
    }

    if ((uint32_t)(now_ms - s_candidate_since_ms) < s_debounce_ms) {
        return DRV_BUTTON_EVT_NONE;
    }

    /* 新电平保持超过消抖时长，确认迁移 */
    s_pressed = s_candidate_pressed;
    s_has_candidate = false;
    return s_pressed ? DRV_BUTTON_EVT_PRESSED : DRV_BUTTON_EVT_RELEASED;
}