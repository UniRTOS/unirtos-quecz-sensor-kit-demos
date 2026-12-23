# 交互式触摸计数器 Demo

## 概述

本示例将 KY-036 触摸模块、JY005 单位数码管、有源蜂鸣器和 RGB LED 组合为触摸计数器。
目录名保留为 interactive_timer，当前实现是计数器，不是倒计时器。
总数保存在 RAM，重启清零；数码管只显示总数的个位。

- 先稳定释放，再稳定触摸，每次加一；持续按住不会连加。
- 计数时蜂鸣 100ms，RGB 按绿、红、蓝、黄、青、紫循环，初始为绿色。
- 显示按 0 到 9 循环；32 位总数达到 `UINT32_MAX` 后饱和，不回绕。
- 默认启动自检先亮红、绿、蓝各 300ms，再蜂鸣 100ms，不依赖触摸输入。
- 自检后从零开始计数；可通过 `COUNTER_STARTUP_SELF_TEST=0` 禁用自检。

## 模块介绍

| 模块 | 用途 | 当前默认行为 |
| --- | --- | --- |
| KY-036 | 数字触摸输入 | DO 低有效，上拉；不使用 AO |
| JY005 | 单位七段加小数点显示 | 共阳，低电平点亮；DP 始终关闭 |
| 有源蜂鸣器 | 计数反馈 | 低电平鸣叫，高电平静音 |
| RGB LED | 颜色反馈 | 高电平点亮，适合直接驱动的共阴器件 |

这里的 JY005 是八路 GPIO 驱动的单位数码管，不是 TM1637/MAX7219 模块。
有源蜂鸣器使用直流控制电平，不提供无源蜂鸣器所需的 PWM 音调驱动；按实物确认极性。

## 连接示例

断电后连接，所有模块共地。下表为 SDK 物理 PIN，不是 GPIO 索引；D 标识按板卡版本核对。

| 模块信号 | SDK PIN | 板上标识 |
| --- | --- | --- |
| KY-036 DO | 22 | D3 |
| 有源蜂鸣器 S | 67 | D9 |
| RGB R | 49 | D13 / CLK |
| RGB G | 62 | D12 / MISO |
| RGB B | 64 | D10 / CS |
| JY005 a | 19 | D0 |
| JY005 b | 20 | D1 |
| JY005 c | 21 | D2 |
| JY005 d | 23 | D4 |
| JY005 e | 25 | D5 |
| JY005 f | 28 | D6 |
| JY005 g | 29 | D7 |
| JY005 DP | 66 | D8 |

GPIO 配置为 3.3V，5V 输入须转换电平；蜂鸣器和超出 GPIO 电流额定值的负载使用合适驱动。
数码管默认 COM 接兼容的 3.3V 电源，各段（含 DP）分别限流，按 a 到 g、DP 段名连接。
共阴数码管 COM 接 GND，设置 `COUNTER_SEG_ACTIVE_HIGH=1`；RGB 默认 COM 接 GND，各色分别限流，共阳器件改为低有效并匹配电源。

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡和烧录/日志环境。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/interactive_timer
```

### 3. 项目结构

```text
interactive_timer/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/interactive_counter_config.h
|   |-- inc/interactive_counter.h
|   |-- src/interactive_counter.c
|   `-- src/main.c
|-- tests/
|-- README.md
`-- README_EN.md
```

### 4. 构建项目

在本 demo 目录的 PowerShell 中执行：

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. 日志展示

```text
[COUNT] SELFTEST begin: R, G, B then buzzer; no touch required
[COUNT] SELFTEST done; release touch before counting
[COUNT] Total=0 Digit=0 Raw=1 Touch=0 Armed=1 Beep=0ms Color=0 Event=0
[COUNT] Total=1 Digit=1 Raw=0 Touch=1 Armed=0 Beep=100ms Color=1 Event=1
```

## 代码概览

### 工作流程

```text
interactive_counter_init() 自动注册启动
	-> 创建普通优先级、3072 字节栈任务
	-> prepare_hardware() 设置 3.3V、检查引脚冲突并初始化 GPIO
	-> feedback_self_test() 执行可用输出自检，随后清零控制器
	-> 读取触摸 -> 更新消抖、计数和蜂鸣 -> 刷新输出与日志
	-> 休眠 20ms -> 下一轮；时间按采样累计
```

| 条件 | 计数 / 输出行为 |
| --- | --- |
| 释放和触摸各稳定 60ms | 加一，显示个位，蜂鸣 100ms，切换颜色 |
| 持续触摸 | 不重复计数；总数到 `UINT32_MAX` 后饱和 |
| 触摸读取失败 | 保留总数及个位，静音、RGB 关闭；恢复后重新释放再触摸 |
| 触摸初始化失败 | 不计数，可用输出仍执行自检；修复后重启 |
| 单路输出初始化失败 | 记录错误，健康通道继续；失败通道不自动重新初始化 |
| 运行时输出写失败 | 记录错误，后续刷新重试；实际输出可能未执行 |
| 电压设置失败或引脚冲突 | 硬件准备失败，修复后重启 |

### 主要 API

| 函数或宏 | 作用 |
| --- | --- |
| `interactive_counter_reset()` | 清零总数、个位、颜色和输入资格 |
| `interactive_counter_input_fault()` | 保留计数，清除触摸资格并取消蜂鸣 |
| `interactive_counter_update()` | 触摸和释放各稳定累计 60ms 后更新状态 |
| `interactive_counter_segments()` | 返回 0 到 9 的标准段码，非法数字返回空码 |
| `qosa_get_pin_default_cfg()` / `qosa_pin_set_func()` | 查询 GPIO 映射并设置复用 |
| `qosa_gpio_init()` / `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | 初始化、读取与写入 GPIO |
| `UNIRTOS_APP_EXPORT` | 以优先级 700 注册 interactive_counter 启动入口 |

## 配置说明

所有下列宏均位于 [main/inc/interactive_counter_config.h](main/inc/interactive_counter_config.h)。

| 配置 | 当前值 | 含义 |
| --- | --- | --- |
| `COUNTER_TOUCH_PIN` / `COUNTER_TOUCH_ACTIVE_HIGH` | 22 / 0 | 低电平触摸 |
| `COUNTER_TOUCH_PULL` | `QOSA_GPIO_PULL_UP` | 输入上拉，独立于有效极性 |
| `COUNTER_BUZZER_PIN` / `COUNTER_BUZZER_ACTIVE_HIGH` | 67 / 0 | 低电平鸣叫 |
| `COUNTER_BUZZER_ENABLED` | 1 | 置 0 禁用蜂鸣反馈及蜂鸣自检 |
| `COUNTER_RGB_RED_PIN` / `COUNTER_RGB_GREEN_PIN` / `COUNTER_RGB_BLUE_PIN` | 49 / 62 / 64 | RGB 输出 |
| `COUNTER_RGB_ACTIVE_HIGH` / `COUNTER_SEG_ACTIVE_HIGH` | 1 / 0 | RGB 高有效、数码管低有效 |
| `COUNTER_STARTUP_SELF_TEST` / `COUNTER_SELF_TEST_MS` | 1 / 300 | 启动自检及每色持续时间 |
| `COUNTER_POLL_MS` / `COUNTER_DEBOUNCE_MS` | 20 / 60 | 轮询与双向消抖时间 |
| `COUNTER_BEEP_MS` / `COUNTER_LOG_MS` | 100 / 1000 | 计数蜂鸣和周期日志时间 |

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。