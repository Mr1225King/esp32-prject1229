#include "app_core.h"

#include <stddef.h>

static const char *const s_state_names[APP_STATE_MAX] = {
    [APP_STATE_BOOT] = "BOOT",
    [APP_STATE_IDLE] = "IDLE",
    [APP_STATE_RECORDING] = "RECORDING",
    [APP_STATE_PLAYING] = "PLAYING",
    [APP_STATE_ERROR] = "ERROR",
};

void app_core_init(app_core_t *core)
{
    if (core == NULL) {
        return;
    }
    core->state = APP_STATE_BOOT;
}

const char *app_state_name(app_state_t state)
{
    if (state < APP_STATE_MAX) {
        return s_state_names[state];
    }
    return "UNKNOWN";
}

app_action_t app_core_dispatch(app_core_t *core, app_event_t evt)
{
    if (core == NULL) {
        return APP_ACT_NONE;
    }

    switch (core->state) {
    case APP_STATE_BOOT:
        if (evt == APP_EVT_BOOT_DONE) {
            core->state = APP_STATE_IDLE;
            return APP_ACT_ENTER_IDLE;
        }
        return APP_ACT_NONE;

    case APP_STATE_IDLE:
        if (evt == APP_EVT_KEY_DOWN) {
            core->state = APP_STATE_RECORDING;
            return APP_ACT_START_RECORD;
        }
        return APP_ACT_NONE;

    case APP_STATE_RECORDING:
        if (evt == APP_EVT_KEY_UP || evt == APP_EVT_RECORD_FULL) {
            core->state = APP_STATE_PLAYING;
            return (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_START_PLAYBACK);
        }
        if (evt == APP_EVT_RECORD_FAIL) {
            core->state = APP_STATE_ERROR;
            return (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_ENTER_ERROR);
        }
        return APP_ACT_NONE;

    case APP_STATE_PLAYING:
        if (evt == APP_EVT_PLAYBACK_DONE) {
            core->state = APP_STATE_IDLE;
            return (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_IDLE);
        }
        if (evt == APP_EVT_PLAYBACK_FAIL) {
            core->state = APP_STATE_ERROR;
            return (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_ERROR);
        }
        return APP_ACT_NONE;

    case APP_STATE_ERROR:
        if (evt == APP_EVT_RECOVER) {
            core->state = APP_STATE_IDLE;
            return APP_ACT_ENTER_IDLE;
        }
        return APP_ACT_NONE;

    default:
        core->state = APP_STATE_ERROR;
        return APP_ACT_ENTER_ERROR;
    }
}