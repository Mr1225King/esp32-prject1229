#include "ota_svc.h"

#include <stdio.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"

static const char *TAG = "ota_svc";

static const char *s_ota_state_name(esp_ota_img_states_t state)
{
    switch (state) {
    case ESP_OTA_IMG_NEW:
        return "NEW";
    case ESP_OTA_IMG_PENDING_VERIFY:
        return "PENDING_VERIFY";
    case ESP_OTA_IMG_VALID:
        return "VALID";
    case ESP_OTA_IMG_INVALID:
        return "INVALID";
    case ESP_OTA_IMG_ABORTED:
        return "ABORTED";
    case ESP_OTA_IMG_UNDEFINED:
        return "UNDEFINED";
    default:
        return "UNKNOWN";
    }
}

static esp_err_t s_read_state(const esp_partition_t *part, esp_ota_img_states_t *state, bool *has_state)
{
    *has_state = false;
    *state = ESP_OTA_IMG_UNDEFINED;
    if (part == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = esp_ota_get_state_partition(part, state);
    if (err == ESP_OK) {
        *has_state = true;
    }
    return err;
}

esp_err_t ota_svc_get_info(ota_svc_info_t *out)
{
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out, 0, sizeof(*out));

    const esp_partition_t *running = esp_ota_get_running_partition();
    const esp_app_desc_t *desc = esp_app_get_description();
    if (running == NULL || desc == NULL) {
        return ESP_ERR_NOT_FOUND;
    }

    snprintf(out->running_label, sizeof(out->running_label), "%s", running->label);
    snprintf(out->running_version, sizeof(out->running_version), "%s", desc->version);

    esp_ota_img_states_t state;
    bool has_state = false;
    if (s_read_state(running, &state, &has_state) == ESP_OK && has_state) {
        snprintf(out->state_name, sizeof(out->state_name), "%s", s_ota_state_name(state));
    } else {
        snprintf(out->state_name, sizeof(out->state_name), "N/A");
    }

    const esp_partition_t *next = esp_ota_get_next_update_partition(NULL);
    out->next_ota_exists = (next != NULL && next != running);
    if (out->next_ota_exists) {
        snprintf(out->next_label, sizeof(out->next_label), "%s", next->label);
    }
    return ESP_OK;
}

esp_err_t ota_svc_log_running_info(void)
{
    ota_svc_info_t info;
    esp_err_t err = ota_svc_get_info(&info);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "get ota info failed: %s", esp_err_to_name(err));
        return err;
    }
    if (info.next_ota_exists) {
        ESP_LOGI(TAG, "fw=%s running=%s state=%s next=%s",
                 info.running_version, info.running_label, info.state_name, info.next_label);
    } else {
        ESP_LOGW(TAG, "fw=%s running=%s state=%s no OTA slot available",
                 info.running_version, info.running_label, info.state_name);
    }
    return ESP_OK;
}

esp_err_t ota_svc_confirm_running_image(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running == NULL) {
        return ESP_ERR_NOT_FOUND;
    }

    esp_ota_img_states_t state;
    bool has_state = false;
    if (s_read_state(running, &state, &has_state) != ESP_OK || !has_state) {
        /* 无 otadata 记录（首次烧录）：无需确认 */
        return ESP_OK;
    }
    if (state != ESP_OTA_IMG_PENDING_VERIFY) {
        return ESP_OK;
    }

    esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "new firmware confirmed, rollback cancelled");
    } else {
        ESP_LOGE(TAG, "confirm firmware failed: %s", esp_err_to_name(err));
    }
    return err;
}

esp_err_t ota_svc_reject_running_image(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running == NULL) {
        return ESP_ERR_NOT_FOUND;
    }

    esp_ota_img_states_t state;
    bool has_state = false;
    if (s_read_state(running, &state, &has_state) != ESP_OK || !has_state
        || state != ESP_OTA_IMG_PENDING_VERIFY) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGE(TAG, "reject running firmware, rollback and reboot");
    return esp_ota_mark_app_invalid_rollback_and_reboot();
}