# ESP32-C3 语音交互机

一套以 **ESP32-C3** 为核心的语音交互终端：目标形成「本地唤醒 → 采集人声 → 语音识别 → 对话理解 → 语音合成播报」的"说完就答"闭环，断网时保留基础本地指令能力。

设计取向是**低成本、可离线起步、可平滑接入云端**，而不是追求极致音质的通用声卡。

## 当前状态

版本 **v0.1.0**（见 [`version.txt`](version.txt)），基于 ESP-IDF v5.4 / ESP32-C3。

已落地 v0.1 基本功能：**按键触发 I2S 录音 → 松开原样回放**，带 LED 状态指示，双 OTA 分区与启动确认/回滚就绪。

| 能力 | 说明 | 状态 |
|---|---|---|
| 本地唤醒 | 唤醒词常驻检测，不联网、不上传音频 | 规划中 |
| 语音采集 | I2S 采集，16 kHz / 16 bit 单声道为主 | 已实现基础（I2S RX，按住按键采集，默认最长 2 s） |
| 音频前端 | AEC 回声消除、NS 降噪、VAD 断句 | 规划中 |
| 语音识别 | 流式 ASR，边说边出字 | 规划中 |
| 对话理解 | 大模型对话，多轮上下文 | 规划中 |
| 语音合成 | 流式 TTS，低首字延迟 | 规划中 |
| 音频播放 | I2S 输出至 DAC/功放，播放时可被打断 | 已实现基础（I2S TX 原样回放录音缓存，暂不支持打断） |
| 交互反馈 | 按键触发、LED 状态、提示音 | 已实现基础（GPIO 按键 + 单路状态 LED；提示音未做） |
| 网络接入 | Wi-Fi 配网（BLE Provisioning 优先） | 规划中 |
| 固件升级 | OTA 双分区 + 回滚 | 地基就绪（ota_0/ota_1 + 启动确认/回滚；升级传输待接） |

**明确不做**：USB 声卡（UAC）、多房间音频同步、本地大模型推理。

### v0.1 行为闭环

上电 → 初始化 BSP/LED/按键/音频 → 自检通过后确认 OTA 镜像 → 空闲 → 按住按键录音 → 松开或录满 2 s 自动停止 → 回放 → 播完回到空闲。录音/回放出错进入错误态，再按一次按键恢复。

| 状态 | LED 指示 |
|---|---|
| 空闲 IDLE | 500 ms 慢闪 |
| 录音 RECORDING | 常亮 |
| 回放 PLAYING | 100 ms 快闪 |
| 错误 ERROR | 50 ms 急促闪烁（初始化失败同样指示；有 PENDING_VERIFY 镜像时会先尝试回滚重启） |

## 仓库结构

```
components/
  app_core/    纯 C 应用状态机（无平台依赖，主机端可单测）
  bsp/         Kconfig 引脚集中定义、board_pins.h、bsp_init()
  drv_led/     单路 GPIO 状态 LED（非阻塞闪烁）
  drv_button/  单路 GPIO 按键（轮询 + 软件消抖）
  audio/       audio_hal 接口 + I2S 标准模式实现（I2S0 双 simplex 通道：RX 麦克风 / TX 功放）
  ota_svc/     OTA 分区/版本信息、启动确认、失败回滚
main/          入口：外设初始化 → 状态机事件循环 → 录音/回放推进
tests/host/    主机端单元测试（app_core 状态机）
partitions.csv Flash 分区表
version.txt    固件版本号单一来源
Agent.md       项目说明与 AI 编码助手工作约定
```

分层原则：上层不直接碰寄存器，驱动不感知业务（`app_core`=app，`audio`/`ota_svc`=services，`drv_*`=drivers，`bsp`=bsp）。

## 硬件说明 ⚠️

以下为**拟定配置**，采购/打板前必须逐项确认，不得当作已确认规格引用：

- **主控**：ESP32-C3（RISC-V 单核，最高 160 MHz），模组型号待定（无 PSRAM，建议 4 MB Flash，如 ESP32-C3-MINI-1）
- **麦克风**：数字 MEMS（I2S/PDM）单麦或双麦阵列，双麦用于 AEC 参考与定向拾音
- **扬声器**：I2S 输出 → 功放 IC → 扬声器，需预留回采通路给 AEC
- **供电**：USB-C 5 V 输入，是否引入 PD 协商待定
- **调试**：USB-Serial-JTAG（免外置调试器），保留 UART0 日志口
- **可用 GPIO**：GPIO0–GPIO21；避开 strapping 引脚 GPIO2/8/9（GPIO8 与 GPIO9 不可同时为低）、内置 Flash 占用的 GPIO12–17、USB Serial/JTAG 占用的 GPIO18/19、UART0 占用的 GPIO20/21

当前代码默认引脚（均定义在 `components/bsp/Kconfig`，可通过 menuconfig 修改；⚠️ 拟定值，尚未上板核对）：

| 功能 | 默认 GPIO | 有效电平 / 说明 |
|---|---|---|
| 状态 LED | 3 | 高电平点亮，普通 GPIO LED（非 WS2812） |
| 用户按键 | 9 | 低电平有效（内部上拉）；GPIO9 为 strapping 引脚，上电/复位时按住会进入下载模式，正式板需换普通 GPIO |
| 麦克风 I2S（I2S0 RX） | BCLK=4, WS=5, DIN=6 | 标准 Philips 模式，适合 INMP441 类数字麦 |
| 功放 I2S（I2S0 TX） | BCLK=10, WS=1, DOUT=7 | 标准 Philips 模式，适合 MAX98357A 类功放；C3 仅 1 个 I2S 控制器，RX/TX 为同控制器上的两个独立 simplex 通道 |
| 音频格式 | — | 16 kHz / 16 bit / 单声道，单次最长 2 s（录音缓存 64 KB 静态分配） |

Flash 分区（`partitions.csv`，按 4 MB Flash 的安全基线）：`nvs 16K` + `otadata 8K` + `phy_init 4K` + `ota_0 1536K` + `ota_1 1536K` + `storage 960K`。无 factory 分区，首刷直接进 `ota_0`；变更分区表后**必须** `idf.py erase-flash`。

## 构建与烧录

依赖 [ESP-IDF v5.4](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.4/esp32c3/index.html)：

```powershell
# 首次
idf.py set-target esp32c3
idf.py menuconfig          # 板型、分区表、引脚等

# 日常
idf.py build
idf.py -p COM3 flash monitor
idf.py size                # 检查 IRAM/DRAM/Flash 余量
idf.py erase-flash         # 分区表变更后必须全擦
```

## 主机端单元测试

无需 ESP-IDF 环境，需要 PowerShell 与 MinGW-w64 gcc（覆盖 `app_core` 全状态×全事件迁移矩阵）：

```powershell
pwsh tests/host/run_tests.ps1
```

也可直接调用 gcc（在仓库根目录，Git Bash）：

```bash
gcc -std=c11 -Wall -Wextra -Werror \
    -I components/app_core/include \
    components/app_core/src/app_core.c \
    tests/host/test_app_core.c \
    -o /tmp/esp32_voice_test_app_core.exe && /tmp/esp32_voice_test_app_core.exe
```

## 文档与约定

- **[Agent.md](Agent.md)**：完整项目说明（目标功能、硬件基线、软件架构、扩展点、构建烧录、编码与提交规范、AI 编码助手工作约定），参与开发前请先阅读。
- 提交信息遵循 Conventional Commits，中文描述"为什么改"；不提交编译产物与 `sdkconfig` 等本地生成文件。
