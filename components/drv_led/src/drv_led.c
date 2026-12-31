#include "drv_led.h"

#include "driver/gpio.h"
#include "soc/soc_caps.h"

static int s_gpio = -1;
static int s_on_level = 1;
static drv_led_pattern_t s_pattern = DRV_LED_OFF;
static bool s_output_on = false;
static bool s_phase_valid = false;
static uint32_t s_last_toggle_ms = 0;

static void s_write_hw(bool on)
{
    if (s_gpio < 0) {
        return;
    }
    gpio_set_level((gpio_num_t)s_gpio, on ? s_on_level : (s_on_level ^ 1));
}

static uint32_t s_half_period_ms(drv_led_pattern_t pattern)
{
    switch (pattern) {
    case DRV_LED_BLINK_SLOW:
        return 500;
    case DRV_LED_BLINK_FAST:
        return 100;
    case DRV_LED_BLINK_RAPID:
        return 50;
    default:
        return 0;
    }
}

esp_err_t drv_led_init(int gpio_num, int active_level)
{
    if (gpio_num < 0 || gpio_num >= SOC_GPIO_PIN_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << gpio_num,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    s_gpio = gpio_num;
    s_on_level = active_level ? 1 : 0;
    s_pattern = DRV_LED_OFF;
    s_output_on = false;
    s_phase_valid = false;
    s_write_hw(false);
    return ESP_OK;
}

esp_err_t drv_led_set_pattern(drv_led_pattern_t pattern)
{
    if (s_gpio < 0) {
        return ESP_ERR_INVALID_STATE;
    }
    if (pattern == s_pattern) {
        return ESP_OK;
    }

    s_pattern = pattern;
    s_phase_valid = false;

    if (pattern == DRV_LED_OFF) {
        s_output_on = false;
        s_write_hw(false);
    } else if (pattern == DRV_LED_ON) {
        s_output_on = true;
        s_write_hw(true);
    }
    return ESP_OK;
}

void drv_led_service(uint32_t now_ms)
{
    if (s_gpio < 0) {
        return;
    }
    uint32_t half = s_half_period_ms(s_pattern);
    if (half == 0) {
        return;
    }

    if (!s_phase_valid) {
        /* 进入闪烁模式：先点亮，再从此刻起计时 */
        s_phase_valid = true;
        s_last_toggle_ms = now_ms;
        s_output_on = true;
        s_write_hw(true);
        return;
    }

    if ((uint32_t)(now_ms - s_last_toggle_ms) >= half) {
        s_last_toggle_ms = now_ms;
        s_output_on = !s_output_on;
        s_write_hw(s_output_on);
    }
}