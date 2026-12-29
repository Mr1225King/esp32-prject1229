#include "bsp.h"

#include "board_pins.h"
#include "esp_chip_info.h"
#include "esp_log.h"

static const char *TAG = "bsp";

esp_err_t bsp_init(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "board=%s target=%s cores=%d rev=%d.%d", bsp_get_name(),
             CONFIG_IDF_TARGET, chip.cores, chip.revision / 100, chip.revision % 100);
    ESP_LOGI(TAG, "pins: led=%d(active=%d) button=%d(active=%d,debounce=%dms)",
             BOARD_PIN_STATUS_LED, BOARD_STATUS_LED_ACTIVE_LEVEL,
             BOARD_PIN_USER_BUTTON, BOARD_USER_BUTTON_ACTIVE_LEVEL,
             BOARD_USER_BUTTON_DEBOUNCE_MS);
    ESP_LOGI(TAG, "pins: mic[bclk=%d ws=%d din=%d] spk[bclk=%d ws=%d dout=%d]",
             BOARD_PIN_MIC_BCLK, BOARD_PIN_MIC_WS, BOARD_PIN_MIC_DIN,
             BOARD_PIN_SPK_BCLK, BOARD_PIN_SPK_WS, BOARD_PIN_SPK_DOUT);
    return ESP_OK;
}

const char *bsp_get_name(void)
{
    return CONFIG_PROJ_BOARD_NAME;
}