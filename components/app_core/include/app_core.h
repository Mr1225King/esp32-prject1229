#pragma once

/**
 * @file app_core.h
 * @brief 语音交互应用核心状态机（纯 C，无平台依赖）
 *
 * 只做状态迁移决策，不操作任何硬件；由 main 把返回的 app_action_t 翻译成
 * 具体的音频/UI 调用。后续接入 ASR/LLM/TTS 时在此扩展事件与动作即可。
 *
 * 基本功能（v0.1）闭环：
 *   BOOT -> IDLE --按键按下--> RECORDING --按键松开/录满--> PLAYING --播完--> IDLE
 *   任意录音/回放失败 -> ERROR --按键--> IDLE
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 应用状态 */
typedef enum {
    APP_STATE_BOOT = 0,  /**< 启动初始化中 */
    APP_STATE_IDLE,      /**< 空闲，等待按键 */
    APP_STATE_RECORDING, /**< 正在采集麦克风音频 */
    APP_STATE_PLAYING,   /**< 正在播放刚采集的音频 */
    APP_STATE_ERROR,     /**< 录音/回放失败，等待按键恢复 */
    APP_STATE_MAX,
} app_state_t;

/** 输入事件 */
typedef enum {
    APP_EVT_BOOT_DONE = 0, /**< 所有外设初始化完成 */
    APP_EVT_KEY_DOWN,      /**< 按键按下（消抖后） */
    APP_EVT_KEY_UP,        /**< 按键松开（消抖后） */
    APP_EVT_RECORD_FULL,   /**< 录音缓冲已满 */
    APP_EVT_RECORD_FAIL,   /**< 录音链路出错 */
    APP_EVT_PLAYBACK_DONE, /**< 本次回放写完 */
    APP_EVT_PLAYBACK_FAIL, /**< 回放链路出错 */
    APP_EVT_RECOVER,       /**< 错误状态下请求恢复（按键触发） */
    APP_EVT_MAX,
} app_event_t;

/** 状态迁移产生的动作位掩码 */
typedef enum {
    APP_ACT_NONE = 0,
    APP_ACT_START_RECORD = 1u << 0,  /**< 启动录音并清零缓冲 */
    APP_ACT_STOP_RECORD = 1u << 1,   /**< 停止录音 */
    APP_ACT_START_PLAYBACK = 1u << 2,/**< 启动回放（无数据时应直接回落） */
    APP_ACT_STOP_PLAYBACK = 1u << 3, /**< 停止回放 */
    APP_ACT_ENTER_IDLE = 1u << 4,    /**< 进入空闲态，UI 切空闲指示 */
    APP_ACT_ENTER_ERROR = 1u << 5,   /**< 进入错误态，UI 切错误指示 */
} app_action_t;

/** 状态机实例 */
typedef struct {
    app_state_t state;
} app_core_t;

/**
 * @brief 初始化状态机到 APP_STATE_BOOT
 * @param core 状态机实例，不能为 NULL
 */
void app_core_init(app_core_t *core);

/**
 * @brief 投递一个事件，返回应执行的动作
 * @param core 状态机实例，不能为 NULL
 * @param evt  事件
 * @return 动作位掩码；当前状态下事件被忽略时返回 APP_ACT_NONE，状态不变
 */
app_action_t app_core_dispatch(app_core_t *core, app_event_t evt);

/**
 * @brief 状态名（日志用）
 * @param state 状态
 * @return 静态字符串，永不为 NULL
 */
const char *app_state_name(app_state_t state);

#ifdef __cplusplus
}
#endif