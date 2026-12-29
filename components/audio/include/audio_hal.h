#pragma once

/**
 * @file audio_hal.h
 * @brief 音频链路硬件抽象层（当前实现：I2S 标准模式，麦克风输入 + 功放输出）
 *
 * 业务层只依赖本接口，不直接接触 I2S 寄存器/引脚；更换 codec 或改用 PDM 时
 * 新增实现文件并在 Kconfig 中选择即可。所有函数返回 esp_err_t，调用方必须判断。
 */

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化音频外设（建立 I2S RX/TX 通道，不使能数据流）
 * @return ESP_OK 成功
 */
esp_err_t audio_hal_init(void);

/**
 * @brief 启动采集（使能 RX 通道）
 */
esp_err_t audio_hal_start_record(void);

/**
 * @brief 读取一段采集数据（阻塞至多 200 ms 或读满 max_bytes）
 * @param buf        输出缓冲
 * @param max_bytes  期望读取的最大字节数
 * @param bytes_read 实际读取字节数（可为 0）
 * @return ESP_OK 成功；超时/参数错误返回对应错误码
 */
esp_err_t audio_hal_read(void *buf, size_t max_bytes, size_t *bytes_read);

/**
 * @brief 停止采集（关闭 RX 通道）
 */
esp_err_t audio_hal_stop_record(void);

/**
 * @brief 启动回放（使能 TX 通道）
 */
esp_err_t audio_hal_start_playback(void);

/**
 * @brief 写入一段待播放数据（阻塞至多 200 ms 或写满 bytes）
 * @param buf           输入数据
 * @param bytes         期望写入字节数
 * @param bytes_written 实际写入字节数
 */
esp_err_t audio_hal_write(const void *buf, size_t bytes, size_t *bytes_written);

/**
 * @brief 停止回放（关闭 TX 通道）
 */
esp_err_t audio_hal_stop_playback(void);

#ifdef __cplusplus
}
#endif