# 倾斜与倾倒报警 Demo

## 概述

本示例联合 KY-020 倾斜开关、KY-017 水银开关、有源蜂鸣器和 LED，实现姿态异常分级提示。
判断依赖安装方向，不测量角度。
两路当前去抖状态必须同时触发才进入 TOPPLED，历史触发不会锁存。
恢复一路后降为 TILT，恢复两路后自动 NORMAL，均需通过去抖，无需复位按钮。

## 模块介绍

| 模块 | 功能 | 默认有效电平 |
| --- | --- | --- |
| KY-020 | 倾斜开关数字输入 | LOW，上拉输入 |
| KY-017 | 水银开关数字输入 | HIGH，上拉输入 |
| 有源蜂鸣器模块 | 倾倒或故障声音提示 | LOW 响，HIGH 静音 |
| LED 模块 | 倾斜、倾倒和故障光提示 | HIGH 亮，LOW 灭 |

传感器批次和安装方向可能改变观察到的触发方向，必须分别校准。
水银开关须保持完整，按当地要求操作和回收。

## 连接示例

断电接线并共地，信号须兼容 3.3V GPIO；蜂鸣器使用带驱动的有源模块，裸 LED 需串联限流电阻。
表中为 SDK PIN，程序运行时查询 GPIO 映射。

| 设备 | 信号 | Quecduino 排针 | 物理 PIN | 默认状态 |
| --- | --- | --- | --- | --- |
| KY-020 | S / 数字输出 | D3 | 22 | LOW 触发，上拉 |
| KY-017 | S / 数字输出 | D4 | 23 | HIGH 触发，上拉 |
| 有源蜂鸣器 | S / 控制 | D9 | 67 | LOW 响 |
| LED | S / 控制 | D13 | 49 | HIGH 亮 |
| 各模块 | VCC | 兼容电源排针 | 不接 GPIO | 核实额定电压 |
| 各模块 | GND | GND | GND | 必须共地 |

## 快速上手

### 1. 开发环境搭建

安装 UniRTOS CLI、工具链和 USB 驱动，准备 EG800ZCN_LA 开发板。
参考官方[快速上手](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/tilt_alarm
```

### 3. 项目结构

```text
tilt_alarm/
  CMakeLists.txt
  env_config.json
  main/inc/tilt_config.h
  main/inc/tilt_alarm.h
  main/src/main.c
  main/src/tilt_alarm.c
  tests/
  README.md
  README_EN.md
```

### 4. 构建项目

在本 demo 目录的 PowerShell 中执行：

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. 日志展示

```text
[TILT] Started KY020_active_high=0 KY017_active_high=1 buzzer_active_high=0 LED_active_high=1
[TILT] KY020Valid=1 Raw=1 Active=0 KY017Valid=1 Raw=0 Active=0 Mode=NORMAL Beep=0 LED=0 BuzzerOK=1 LedOK=1
[TILT] KY020Valid=1 Raw=0 Active=1 KY017Valid=1 Raw=1 Active=1 Mode=TOPPLED Beep=1 LED=1 BuzzerOK=1 LedOK=1
[TILT] Output unavailable; requested indication is not guaranteed
```

## 代码概览

### 工作流程

```text
tilt_demo_init() 创建任务
  -> setup_hardware() 设置 3.3V、映射 PIN、先关闭输出再初始化输入
  -> tilt_alarm_reset() 从 FAULT 开始
  -> 每 20ms 读取输入 -> 两路独立累计 60ms 稳定时间
  -> tilt_alarm_update() 判定模式、更新相位 -> 独立写入两路输出
  -> 休眠 -> 下一轮；模式变化重置相位
```

| KY-020 触发 / 条件 | KY-017 触发 | 日志模式 | LED | 蜂鸣器 / 行为 |
| --- | --- | --- | --- | --- |
| 否 | 否 | NORMAL | 关闭 | 关闭 |
| 是 | 否 | TILT | 亮 500ms / 灭 500ms | 关闭 |
| 否 | 是 | TILT | 亮 500ms / 灭 500ms | 关闭 |
| 是 | 是 | TOPPLED | 常亮 | 响 100ms / 停 100ms |
| 任一路无效或尚未通过初始确认 | 任意 | FAULT | 亮 500ms / 灭 500ms | 同相慢鸣；恢复需重新去抖 |
| 全局 3.3V 设置失败 | 任意 | 任务退出 | 不再更新 | 不继续监测 |
| 单 PIN 初始化失败 | 任意 | 记录错误 | 其他通道继续 | 不自动重新初始化 |
| 任一路输出写入失败 | 任意 | 记录错误 | 两路独立重试 | 不阻止另一输出，提示可能缺失 |
| 输入断线但仍可读取 | 取决于上拉 | 按读值判定 | 按状态输出 | KY017 可能触发，KY020 可能不触发 |

### 主要 API

| 接口 | 用途 |
| --- | --- |
| `tilt_alarm_reset()` | 清空控制状态，设置初始 FAULT |
| `tilt_alarm_update()` | 独立去抖、模式判定与相位更新 |
| `qosa_get_pin_default_cfg()` | 查询物理 PIN 对应的 GPIO 配置 |
| `qosa_gpio_init()` / `qosa_gpio_get_level()` | 初始化 GPIO / 读取开关 |
| `qosa_gpio_set_level()` | 写入 LED 和蜂鸣器输出 |
| `qosa_task_create()` / `qosa_task_sleep_ms()` | 创建任务 / 轮询休眠 |

## 配置说明

参数集中在 [main/inc/tilt_config.h](main/inc/tilt_config.h)。

| 宏 | 默认值 | 含义 |
| --- | --- | --- |
| `TILT_KY020_PIN` / `TILT_KY017_PIN` | 22 / 23 | 输入物理 PIN |
| `TILT_BUZZER_PIN` / `TILT_LED_PIN` | 67 / 49 | 输出物理 PIN |
| `TILT_KY020_ACTIVE_HIGH` / `TILT_KY017_ACTIVE_HIGH` | 0 / 1 | KY020 LOW、KY017 HIGH 有效 |
| `TILT_KY020_PULL` / `TILT_KY017_PULL` | `QOSA_GPIO_PULL_UP` | 两路均上拉 |
| `TILT_BUZZER_ACTIVE_HIGH` / `TILT_LED_ACTIVE_HIGH` | 0 / 1 | 蜂鸣器 LOW、LED HIGH 有效 |
| `TILT_POLL_MS` / `TILT_DEBOUNCE_MS` | 20 / 60 | 轮询 / 各路去抖，累计采样 ms |
| `TILT_WARNING_HALF_MS` | 500 | 单路倾斜 LED 亮停半周期，ms |
| `TILT_ALARM_HALF_MS` | 100 | 双路倾倒蜂鸣响停半周期，ms |
| `TILT_FAULT_HALF_MS` | 500 | 故障灯/声音半周期，ms |
| `TILT_LOG_MS` | 1000 | 周期日志累计间隔，ms |

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。