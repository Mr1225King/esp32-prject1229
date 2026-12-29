/*
 * app_core 状态机主机端单元测试
 * 运行：pwsh tests/host/run_tests.ps1
 */
#include <stdio.h>
#include <string.h>

#include "app_core.h"

static int s_checks;
static int s_failures;

#define CHECK(cond)                                                               \
    do {                                                                          \
        s_checks++;                                                               \
        if (!(cond)) {                                                            \
            s_failures++;                                                         \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                         \
    } while (0)

typedef struct {
    app_state_t next;
    app_action_t act;
} expect_t;

/* 期望迁移表：与 app_core.c 的设计一一对应 */
static expect_t s_expect(app_state_t s, app_event_t e)
{
    expect_t r = { .next = s, .act = APP_ACT_NONE };

    switch (s) {
    case APP_STATE_BOOT:
        if (e == APP_EVT_BOOT_DONE) {
            r.next = APP_STATE_IDLE;
            r.act = APP_ACT_ENTER_IDLE;
        }
        break;
    case APP_STATE_IDLE:
        if (e == APP_EVT_KEY_DOWN) {
            r.next = APP_STATE_RECORDING;
            r.act = APP_ACT_START_RECORD;
        }
        break;
    case APP_STATE_RECORDING:
        if (e == APP_EVT_KEY_UP || e == APP_EVT_RECORD_FULL) {
            r.next = APP_STATE_PLAYING;
            r.act = (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_START_PLAYBACK);
        } else if (e == APP_EVT_RECORD_FAIL) {
            r.next = APP_STATE_ERROR;
            r.act = (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_ENTER_ERROR);
        }
        break;
    case APP_STATE_PLAYING:
        if (e == APP_EVT_PLAYBACK_DONE) {
            r.next = APP_STATE_IDLE;
            r.act = (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_IDLE);
        } else if (e == APP_EVT_PLAYBACK_FAIL) {
            r.next = APP_STATE_ERROR;
            r.act = (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_ERROR);
        }
        break;
    case APP_STATE_ERROR:
        if (e == APP_EVT_RECOVER) {
            r.next = APP_STATE_IDLE;
            r.act = APP_ACT_ENTER_IDLE;
        }
        break;
    default:
        break;
    }
    return r;
}

static void test_init_and_names(void)
{
    app_core_t core;
    memset(&core, 0xFF, sizeof(core));
    app_core_init(&core);
    CHECK(core.state == APP_STATE_BOOT);

    /* 所有状态都有可读名字，越界不崩溃 */
    for (int i = 0; i < APP_STATE_MAX; i++) {
        const char *name = app_state_name((app_state_t)i);
        CHECK(name != NULL && name[0] != '\0');
        CHECK(strcmp(name, "UNKNOWN") != 0);
    }
    CHECK(strcmp(app_state_name((app_state_t)APP_STATE_MAX), "UNKNOWN") == 0);

    /* NULL 防御 */
    app_core_init(NULL);
    CHECK(app_core_dispatch(NULL, APP_EVT_BOOT_DONE) == APP_ACT_NONE);
}

static void test_full_transition_matrix(void)
{
    /* 每个状态 × 每个事件：下一状态与动作必须与期望表完全一致 */
    for (int s = 0; s < APP_STATE_MAX; s++) {
        for (int e = 0; e < APP_EVT_MAX; e++) {
            app_core_t core = { .state = (app_state_t)s };
            expect_t exp = s_expect((app_state_t)s, (app_event_t)e);

            app_action_t act = app_core_dispatch(&core, (app_event_t)e);
            if (core.state != exp.next || act != exp.act) {
                s_failures++;
                printf("  FAIL matrix state=%s evt=%d: got (state=%s act=0x%x) expect (state=%s act=0x%x)\n",
                       app_state_name((app_state_t)s), e, app_state_name(core.state), act,
                       app_state_name(exp.next), exp.act);
            }
            s_checks++;

            /* 被忽略的事件必须保持状态不变且无动作 */
            if (act == APP_ACT_NONE && exp.act == APP_ACT_NONE) {
                CHECK(core.state == (app_state_t)s);
            }
        }
    }
}

static void test_happy_path_sequence(void)
{
    app_core_t core;
    app_core_init(&core);

    CHECK(app_core_dispatch(&core, APP_EVT_BOOT_DONE) == APP_ACT_ENTER_IDLE);
    CHECK(core.state == APP_STATE_IDLE);

    CHECK(app_core_dispatch(&core, APP_EVT_KEY_DOWN) == APP_ACT_START_RECORD);
    CHECK(core.state == APP_STATE_RECORDING);

    CHECK(app_core_dispatch(&core, APP_EVT_KEY_UP)
          == (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_START_PLAYBACK));
    CHECK(core.state == APP_STATE_PLAYING);

    CHECK(app_core_dispatch(&core, APP_EVT_PLAYBACK_DONE)
          == (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_IDLE));
    CHECK(core.state == APP_STATE_IDLE);

    /* 回到 IDLE 后可以再次开始一轮 */
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_DOWN) == APP_ACT_START_RECORD);
    CHECK(core.state == APP_STATE_RECORDING);
}

static void test_record_full_and_short_press(void)
{
    app_core_t core = { .state = APP_STATE_RECORDING };
    /* 按住不放直到缓冲录满：自动停止录音并转入回放 */
    CHECK(app_core_dispatch(&core, APP_EVT_RECORD_FULL)
          == (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_START_PLAYBACK));
    CHECK(core.state == APP_STATE_PLAYING);

    /* 回放中按键事件被忽略（暂不支持打断） */
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_DOWN) == APP_ACT_NONE);
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_UP) == APP_ACT_NONE);
    CHECK(core.state == APP_STATE_PLAYING);

    /* 回放完成后即使残留 KEY_UP 也不应触发录音 */
    CHECK(app_core_dispatch(&core, APP_EVT_PLAYBACK_DONE)
          == (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_IDLE));
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_UP) == APP_ACT_NONE);
    CHECK(core.state == APP_STATE_IDLE);
}

static void test_error_paths_and_recover(void)
{
    app_core_t core = { .state = APP_STATE_RECORDING };
    CHECK(app_core_dispatch(&core, APP_EVT_RECORD_FAIL)
          == (app_action_t)(APP_ACT_STOP_RECORD | APP_ACT_ENTER_ERROR));
    CHECK(core.state == APP_STATE_ERROR);

    /* ERROR 下普通按键/放键事件不误触发录音 */
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_DOWN) == APP_ACT_NONE);
    CHECK(app_core_dispatch(&core, APP_EVT_KEY_UP) == APP_ACT_NONE);
    CHECK(core.state == APP_STATE_ERROR);

    /* 恢复 */
    CHECK(app_core_dispatch(&core, APP_EVT_RECOVER) == APP_ACT_ENTER_IDLE);
    CHECK(core.state == APP_STATE_IDLE);

    /* 回放失败同样进入 ERROR */
    core.state = APP_STATE_PLAYING;
    CHECK(app_core_dispatch(&core, APP_EVT_PLAYBACK_FAIL)
          == (app_action_t)(APP_ACT_STOP_PLAYBACK | APP_ACT_ENTER_ERROR));
    CHECK(core.state == APP_STATE_ERROR);
}

static void test_boot_ignores_other_events(void)
{
    app_core_t core;
    app_core_init(&core);

    /* 启动未完成前，按键/失败事件都不能让状态机提前工作 */
    const app_event_t evts[] = { APP_EVT_KEY_DOWN, APP_EVT_KEY_UP, APP_EVT_RECORD_FAIL,
                                 APP_EVT_PLAYBACK_DONE, APP_EVT_RECOVER };
    for (size_t i = 0; i < sizeof(evts) / sizeof(evts[0]); i++) {
        CHECK(app_core_dispatch(&core, evts[i]) == APP_ACT_NONE);
        CHECK(core.state == APP_STATE_BOOT);
    }
}

int main(void)
{
    printf("[host] app_core tests\n");

    test_init_and_names();
    test_full_transition_matrix();
    test_happy_path_sequence();
    test_record_full_and_short_press();
    test_error_paths_and_recover();
    test_boot_ignores_other_events();

    printf("[host] checks=%d failures=%d\n", s_checks, s_failures);
    if (s_failures == 0) {
        printf("[host] PASS\n");
        return 0;
    }
    printf("[host] FAILED\n");
    return 1;
}