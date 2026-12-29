#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"

#include "app_core.h"
#include "audio_hal.h"
#include "board_pins.h"
#include "bsp.h"
#include "drv_button.h"
#include "drv_led.h"
#include "ota_svc.h"

static const char *TAG = "main";

/* 音频分块：20 ms @ 16 kHz */
#define AUDIO_CHUNK_SAMPLES 320u
#define AUDIO_CHUNK_BYTES (AUDIO_CHUNK_SAMPLES * sizeof(int16_t))

/* 录音缓存：启动期静态分配，避免运行期堆碎片 */
#define RECORD_BUF_SAMPLES ((size_t)CONFIG_PROJ_AUDIO_SAMPLE_RATE * (size_t)CONFIG_PROJ_AUDIO_RECORD_SECONDS)
static int16_t s_record_buf[RECORD_BUF_SAMPLES];
static size_t s_record_bytes;
static size_t s_play_offset;
static app_core_t s_app;

static void post_event(app_event_t evt);

static drv_led_pattern_t s_led_pattern_for_state(app_state_t state)
{
    switch (state) {
    case APP_STATE_IDLE:
        return DRV_LED_BLINK_SLOW;
    case APP_STATE_RECORDING:
        return DRV_LED_ON;
    case APP_STATE_PLAYING:
        return DRV_LED_BLINK_FAST;
    case APP_STATE_ERROR:
        return DRV_LED_BLINK_RAPID;
    default:
        return DRV_LED_OFF;
    }
}

/* 执行状态机返回的动作；动作失败时向状态机投递失败事件 */
static void execute_actions(app_action_t act)
{
    if (act & APP_ACT_STOP_RECORD) {
        esp_err_t err = audio_hal_stop_record();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "stop_record failed: %s", esp_err_to_name(err));
        }
    }
    if (act & APP_ACT_STOP_PLAYBACK) {
        esp_err_t err = audio_hal_stop_playback();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "stop_playback failed: %s", esp_err_to_name(err));
        }
    }

    if (act & APP_ACT_START_RECORD) {
        s_record_bytes = 0;
        esp_err_t err = audio_hal_start_record();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "start_record failed: %s", esp_err_to_name(err));
            post_event(APP_EVT_RECORD_FAIL);
            return;
        }
    }

    if (act & APP_ACT_START_PLAYBACK) {
        s_play_offset = 0;
        if (s_record_bytes == 0) {
            ESP_LOGI(TAG, "no audio captured, skip playback");
            post_event(APP_EVT_PLAYBACK_DONE);
            return;
        }
        esp_err_t err = audio_hal_start_playback();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "start_playback failed: %s", esp_err_to_name(err));
            post_event(APP_EVT_PLAYBACK_FAIL);
            return;
        }
        ESP_LOGI(TAG, "playback %u bytes", (unsigned)s_record_bytes);
    }
}

static void post_event(app_event_t evt)
{
    app_state_t prev = s_app.state;
    app_action_t act = app_core_dispatch(&s_app, evt);

    if (s_app.state != prev) {
        ESP_LOGI(TAG, "state: %s -> %s (evt=%d)", app_state_name(prev),
                 app_state_name(s_app.state), (int)evt);
        (void)drv_led_set_pattern(s_led_pattern_for_state(s_app.state));
    }
    execute_actions(act);
}

/* 初始化失败：尝试回滚 OTA；无可回滚镜像时停在错误闪烁便于定位 */
static void s_halt_on_init_error(const char *what, esp_err_t err)
{
    ESP_LOGE(TAG, "init failed: %s (%s)", what, esp_err_to_name(err));
    (void)drv_led_set_pattern(DRV_LED_BLINK_RAPID);
    (void)ota_svc_reject_running_image(); /* PENDING_VERIFY 时直接回滚重启 */

    for (;;) {
        uint32_t now = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
        drv_led_service(now);
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

/* 录音态：持续读 I2S 到缓存；回放态：持续把缓存写回 I2S */
static void s_service_audio(void)
{
    if (s_app.state == APP_STATE_RECORDING) {
        size_t remain = sizeof(s_record_buf) - s_record_bytes;
        if (remain == 0) {
            post_event(APP_EVT_RECORD_FULL);
            return;
        }
        size_t want = (remain < AUDIO_CHUNK_BYTES) ? remain : AUDIO_CHUNK_BYTES;
        size_t got = 0;
        esp_err_t err = audio_hal_read((uint8_t *)s_record_buf + s_record_bytes, want, &got);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "mic read failed: %s", esp_err_to_name(err));
            post_event(APP_EVT_RECORD_FAIL);
            return;
        }
        s_record_bytes += got;
        if (s_record_bytes >= sizeof(s_record_buf)) {
            post_event(APP_EVT_RECORD_FULL);
        }
    } else if (s_app.state == APP_STATE_PLAYING) {
        if (s_play_offset >= s_record_bytes) {
            post_event(APP_EVT_PLAYBACK_DONE);
            return;
        }
        size_t remain = s_record_bytes - s_play_offset;
        size_t chunk = (remain < AUDIO_CHUNK_BYTES) ? remain : AUDIO_CHUNK_BYTES;
        size_t written = 0;
        esp_err_t err = audio_hal_write((const uint8_t *)s_record_buf + s_play_offset, chunk, &written);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "speaker write failed: %s", esp_err_to_name(err));
            post_event(APP_EVT_PLAYBACK_FAIL);
            return;
        }
        s_play_offset += written;
        if (s_play_offset >= s_record_bytes) {
            post_event(APP_EVT_PLAYBACK_DONE);
        }
    }
}

void app_main(void)
{
    esp_err_t err = bsp_init();
    if (err != ESP_OK) {
        s_halt_on_init_error("bsp", err);
    }

    err = drv_led_init(BOARD_PIN_STATUS_LED, BOARD_STATUS_LED_ACTIVE_LEVEL);
    if (err != ESP_OK) {
        s_halt_on_init_error("led", err);
    }

    err = drv_button_init(BOARD_PIN_USER_BUTTON, BOARD_USER_BUTTON_ACTIVE_LEVEL,
                          BOARD_USER_BUTTON_DEBOUNCE_MS);
    if (err != ESP_OK) {
        s_halt_on_init_error("button", err);
    }

    err = audio_hal_init();
    if (err != ESP_OK) {
        s_halt_on_init_error("audio", err);
    }

    err = ota_svc_log_running_info();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ota info unavailable: %s", esp_err_to_name(err));
    }

    /* 外设自检全部通过：确认新固件有效，取消回滚（若有） */
    err = ota_svc_confirm_running_image();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "confirm running image failed: %s", esp_err_to_name(err));
    }

    app_core_init(&s_app);
    post_event(APP_EVT_BOOT_DONE);
    ESP_LOGI(TAG, "ready: hold button to record, release to play back");

    for (;;) {
        uint32_t now = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);

        drv_button_event_t bev = drv_button_poll(now);
        if (bev == DRV_BUTTON_EVT_PRESSED) {
            if (s_app.state == APP_STATE_ERROR) {
                post_event(APP_EVT_RECOVER);
            } else {
                post_event(APP_EVT_KEY_DOWN);
            }
        } else if (bev == DRV_BUTTON_EVT_RELEASED) {
            post_event(APP_EVT_KEY_UP);
        }

        s_service_audio();

        drv_led_service(now);

        if (s_app.state == APP_STATE_IDLE || s_app.state == APP_STATE_ERROR
            || s_app.state == APP_STATE_BOOT) {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
}