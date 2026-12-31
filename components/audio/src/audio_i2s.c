#include "audio_hal.h"

#include <stdbool.h>
#include "board_pins.h"
#include "driver/i2s_std.h"
#include "esp_log.h"

/*
 * 硬件映射（默认值见 components/bsp/Kconfig，均为 TODO(确认项)）：
 *   ESP32-C3 仅有 1 个 I2S 控制器（I2S_NUM_0），其 I2S 硬件为 v2 版本，支持在
 *   同一控制器上分别注册 RX/TX 两个 simplex 通道，各自使用独立的时钟与 GPIO。
 *   I2S_NUM_0 RX：BCLK/WS 输出给麦克风，DIN 接收麦克风数据（如 INMP441）
 *   I2S_NUM_0 TX：BCLK/WS/DOUT 输出给功放（如 MAX98357A）
 * 两路独立时钟与引脚，避免全双工共享时钟下 mic/功放时钟约束互相牵制。
 */

#define AUDIO_I2S_MIC_PORT I2S_NUM_0
#define AUDIO_I2S_SPK_PORT I2S_NUM_0
#define AUDIO_IO_TIMEOUT_MS 200

static const char *TAG = "audio";
static i2s_chan_handle_t s_rx;
static i2s_chan_handle_t s_tx;
static bool s_inited;
static bool s_rx_enabled;
static bool s_tx_enabled;

static esp_err_t s_init_rx(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(AUDIO_I2S_MIC_PORT, I2S_ROLE_MASTER);
    esp_err_t err = i2s_new_channel(&chan_cfg, NULL, &s_rx);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CONFIG_PROJ_AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)BOARD_PIN_MIC_BCLK,
            .ws = (gpio_num_t)BOARD_PIN_MIC_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = (gpio_num_t)BOARD_PIN_MIC_DIN,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    err = i2s_channel_init_std_mode(s_rx, &std_cfg);
    if (err != ESP_OK) {
        i2s_del_channel(s_rx);
        s_rx = NULL;
        return err;
    }
    return ESP_OK;
}

static esp_err_t s_init_tx(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(AUDIO_I2S_SPK_PORT, I2S_ROLE_MASTER);
    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx, NULL);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CONFIG_PROJ_AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)BOARD_PIN_SPK_BCLK,
            .ws = (gpio_num_t)BOARD_PIN_SPK_WS,
            .dout = (gpio_num_t)BOARD_PIN_SPK_DOUT,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    err = i2s_channel_init_std_mode(s_tx, &std_cfg);
    if (err != ESP_OK) {
        i2s_del_channel(s_tx);
        s_tx = NULL;
        return err;
    }
    return ESP_OK;
}

esp_err_t audio_hal_init(void)
{
    if (s_inited) {
        return ESP_OK;
    }

    esp_err_t err = s_init_rx();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "init mic I2S failed: %s", esp_err_to_name(err));
        return err;
    }
    err = s_init_tx();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "init speaker I2S failed: %s", esp_err_to_name(err));
        i2s_del_channel(s_rx);
        s_rx = NULL;
        return err;
    }

    s_inited = true;
    ESP_LOGI(TAG, "I2S ready: %d Hz, 16 bit, mono, max %d s",
             CONFIG_PROJ_AUDIO_SAMPLE_RATE, CONFIG_PROJ_AUDIO_RECORD_SECONDS);
    return ESP_OK;
}

esp_err_t audio_hal_start_record(void)
{
    if (!s_inited || s_rx == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_rx_enabled) {
        return ESP_OK;
    }
    esp_err_t err = i2s_channel_enable(s_rx);
    if (err == ESP_OK) {
        s_rx_enabled = true;
    }
    return err;
}

esp_err_t audio_hal_read(void *buf, size_t max_bytes, size_t *bytes_read)
{
    if (!s_inited || s_rx == NULL || buf == NULL || bytes_read == NULL || !s_rx_enabled) {
        return ESP_ERR_INVALID_ARG;
    }
    *bytes_read = 0;
    return i2s_channel_read(s_rx, buf, max_bytes, bytes_read, AUDIO_IO_TIMEOUT_MS);
}

esp_err_t audio_hal_stop_record(void)
{
    if (!s_inited || s_rx == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!s_rx_enabled) {
        return ESP_OK;
    }
    esp_err_t err = i2s_channel_disable(s_rx);
    if (err == ESP_OK) {
        s_rx_enabled = false;
    }
    return err;
}

esp_err_t audio_hal_start_playback(void)
{
    if (!s_inited || s_tx == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_tx_enabled) {
        return ESP_OK;
    }
    esp_err_t err = i2s_channel_enable(s_tx);
    if (err == ESP_OK) {
        s_tx_enabled = true;
    }
    return err;
}

esp_err_t audio_hal_write(const void *buf, size_t bytes, size_t *bytes_written)
{
    if (!s_inited || s_tx == NULL || buf == NULL || bytes_written == NULL || !s_tx_enabled) {
        return ESP_ERR_INVALID_ARG;
    }
    *bytes_written = 0;
    return i2s_channel_write(s_tx, buf, bytes, bytes_written, AUDIO_IO_TIMEOUT_MS);
}

esp_err_t audio_hal_stop_playback(void)
{
    if (!s_inited || s_tx == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!s_tx_enabled) {
        return ESP_OK;
    }
    esp_err_t err = i2s_channel_disable(s_tx);
    if (err == ESP_OK) {
        s_tx_enabled = false;
    }
    return err;
}