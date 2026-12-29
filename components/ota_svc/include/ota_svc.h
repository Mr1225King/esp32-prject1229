#pragma once

/**
 * @file ota_svc.h
 * @brief OTA 基础服务：分区/版本信息、启动确认与失败回滚
 *
 * v0.1 只落地 OTA 的"地基"：双 OTA 分区 + 启动自检确认 + 失败回滚。
 * 后续接入 Wi-Fi 后，在写新镜像前调用 ota_svc_get_info() 确认升级槽位可用，
 * 写入完成后重启，由本服务的启动确认逻辑决定保留还是回滚。
 */

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 运行镜像与升级槽位信息 */
typedef struct {
    char running_label[17];    /**< 当前运行分区名，如 ota_0 */
    char running_version[33];  /**< 固件版本（来自 version.txt -> esp_app_desc） */
    char state_name[24];       /**< OTA 镜像状态名 */
    char next_label[17];       /**< 下一个可写 OTA 分区名，如 ota_1 */
    bool next_ota_exists;      /**< 是否存在可写升级槽位 */
} ota_svc_info_t;

/**
 * @brief 获取当前运行分区与下一个升级槽位信息
 * @param out 输出结构，不能为 NULL
 * @return ESP_OK 成功
 */
esp_err_t ota_svc_get_info(ota_svc_info_t *out);

/**
 * @brief 打印运行分区/版本/升级槽位信息（启动日志用）
 */
esp_err_t ota_svc_log_running_info(void);

/**
 * @brief 确认当前运行镜像有效（启动自检通过后调用）
 *
 * 若当前镜像处于 PENDING_VERIFY（刚 OTA 完成首次启动），标记为有效并取消回滚；
 * 首次烧录或普通启动时直接返回 ESP_OK。
 */
esp_err_t ota_svc_confirm_running_image(void);

/**
 * @brief 拒绝当前运行镜像并回滚重启（仅当处于 PENDING_VERIFY 时有效）
 * @return ESP_OK 表示已触发回滚重启（通常不会返回）；无回滚可用时返回 ESP_ERR_INVALID_STATE
 */
esp_err_t ota_svc_reject_running_image(void);

#ifdef __cplusplus
}
#endif