# 红外与超声波联合避障报警 Demo

## 概述

本示例联合 KY-032 红外避障、HC-SR04 超声波、有源蜂鸣器和 RGB LED 提示障碍状态。
报警必须同时满足红外 OUT 为 LOW、本轮距离有效且严格小于 200mm，恰好 200mm 不报警。
默认开启启动输出自检和始终测距诊断，无红外去抖或报警锁存，不复用旧距离。

## 模块介绍

| 模块 | 功能 | 默认电平 |
| --- | --- | --- |
| KY-032 | 红外反射障碍检测 | 输入上拉，LOW 为障碍 |
| HC-SR04 | 通过回波脉宽计算距离 | TRIG 脉冲输出，ECHO 输入 |
| 有源蜂鸣器 | 报警声音 | LOW 响，HIGH 静音 |
| RGB LED | 绿 / 蓝 / 红 / 黄提示 | 各通道 HIGH 亮 |

KY-032 不识别人或物体类别，需调整 EN/跳线、灵敏度和安装角度。
HC-SR04 接受距离范围为 20–4000mm，约 2cm 内存在盲区。

## 连接示例

断电接线并共地，信号须兼容 3.3V GPIO；蜂鸣器使用带驱动的有源模块，RGB 各通道需限流。
HC-SR04 的 5V ECHO 必须经电平转换降至 3.3V GPIO 允许范围，禁止直连。

| 模块信号 | 物理 PIN | Quecduino 排针 |
| --- | --- | --- |
| KY-032 OUT | 23 | D4，不是 D3 |
| HC-SR04 TRIG | 19 | D0 |
| HC-SR04 ECHO，经降压电平转换 | 20 | D1 |
| 蜂鸣器 S | 67 | D9 |
| RGB R | 49 | D13 / CLK |
| RGB G | 62 | D12 / MISO |
| RGB B | 64 | D10 / CS |
| HC-SR04 VCC | 模块要求的 5V 电源 | 电源排针，不能接 GPIO |
| 其他模块 VCC | 各模块兼容电源 | 核实额定电压 |
| 所有 GND | GND | 共地 |

## 快速上手

### 1. 开发环境搭建

安装 UniRTOS CLI、工具链和 USB 驱动，准备 EG800ZCN_LA 开发板。
参考官方[快速上手](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/smart_avoidance
```

### 3. 项目结构

```text
smart_avoidance/
  CMakeLists.txt
  env_config.json
  main/inc/avoidance_config.h
  main/inc/avoidance.h
  main/inc/avoidance_ultrasonic.h
  main/src/main.c
  main/src/avoidance.c
  main/src/avoidance_ultrasonic.c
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
[AVOID] SELFTEST begin: R/G/B then buzzer, independent of sensors
[AVOID] SELFTEST done
[AVOID] Started: IR LOW active, threshold=200mm buzzer_active_high=0 RGB_active_high=1
[AVOID] Diagnostic measure_always=1; alarm still requires IR LOW AND near distance
[AVOID] IRValid=1 Raw=0 Obstacle=1 USReady=1 Measured=1 DistanceValid=1 Distance=150mm State=ALARM
[US] Result=NO_ECHO_RISE Echo=0 ClockStart=14 ClockLast=25014 Pulse=0us Expired=0
```

## 代码概览

### 工作流程

```text
smart_avoidance_init() 创建任务 -> setup_pins() 设置 3.3V、映射 PIN、关闭输出
  -> feedback_self_test() 依次请求 R/G/B/蜂鸣器各 300ms，不依赖传感器
  -> 创建测距定时器 -> 读取红外 -> 默认每轮测距 -> 再读红外
  -> avoidance_decide() 联合判定；默认诊断模式将测距故障覆盖为 FAULT
  -> 更新灯光/声音 -> 休眠 100ms -> 下一轮（距离重新置为无效）
ALARM 每轮翻转红灯/声音，进入新状态从 ON 开始；相位含采集和调度开销
```

| 输入 / 条件 | 日志状态 | 输出 / 行为 |
| --- | --- | --- |
| 红外 HIGH，默认诊断测距正常 | CLEAR | 绿灯、静音 |
| 红外 LOW，有效距离 < 200mm | ALARM | 红灯和蜂鸣器同相开关 |
| 红外 LOW，有效距离 >= 200mm | FAR | 蓝灯、静音；含恰好 200mm |
| 红外读取失败，或红外 LOW 时距离无效 | FAULT | 黄灯、静音，距离未知 |
| 默认诊断下超声波不可用或测量失败，含红外 HIGH | FAULT | 黄灯、静音，不复用旧距离 |
| 关闭始终测距，红外 HIGH | CLEAR | 绿灯、静音；本轮未测距不表示测距成功 |
| `NO_ECHO_RISE` / `ECHO_HIGH_BEFORE_TRIGGER` / `ECHO_HIGH_TIMEOUT` | 测距无效 | 无回波、触发前已 HIGH 或 HIGH 超时 |
| `CLOCK_NOT_ADVANCING_OR_POLL_LIMIT` / `CLOCK_REVERSED_OR_ERROR` | 测距无效 | 时钟停滞、倒退、出错或轮询预算耗尽 |
| `TIMER_START_ERROR` / `TIMER_STOP_ERROR` / `INVALID_ARGUMENT_OR_TIMER` | 测距无效 | 定时器或参数错误，含停止清理失败 |
| `ECHO_READ_ERROR` / `PULSE_OUT_OF_RANGE` | 测距无效 | 读取失败或脉宽超范围 |
| `TRIG_WRITE_OR_CLOCK_ERROR` / `TRIG_LOW_CLEANUP_ERROR` | 测距无效 | TRIG/时钟异常或恢复 LOW 失败 |
| 全局 3.3V 设置失败 | 任务退出 | 不继续监测 |
| 单 PIN 初始化失败 / 输出写失败 | 记录错误 | 可用通道继续；初始化不重试，输出写入后续重试 |

### 主要 API

| 接口 | 用途 |
| --- | --- |
| `avoidance_decide()` | 红外与距离联合判定 |
| `avoidance_echo_mm()` | 校验回波并换算距离 |
| `avoidance_ultrasonic_init()` / `avoidance_ultrasonic_read()` | 建立定时器 / 采集本轮距离 |
| `avoidance_ultrasonic_status()` | 获取最近测距状态字符串 |
| `qosa_hw_timer_create()` / `qosa_hw_timer_start()` | 创建 / 启动硬件定时器 |
| `qosa_hw_timer_get_count()` / `qosa_hw_timer_stop()` | 读取计数 / 停止定时器 |

## 配置说明

参数集中在 [main/inc/avoidance_config.h](main/inc/avoidance_config.h)，固定测距参数见表末。

| 宏 | 默认值 | 含义 |
| --- | --- | --- |
| `AVOID_IR_PIN` / `AVOID_TRIG_PIN` / `AVOID_ECHO_PIN` | 23 / 19 / 20 | 输入与测距物理 PIN |
| 红外极性（任务固定） | LOW 有效 | 无独立极性宏 |
| `AVOID_BUZZER_PIN` | 67 | 蜂鸣器物理 PIN |
| `AVOID_RGB_RED_PIN` / `AVOID_RGB_GREEN_PIN` / `AVOID_RGB_BLUE_PIN` | 49 / 62 / 64 | RGB 物理 PIN |
| `AVOID_BUZZER_ACTIVE_HIGH` / `AVOID_RGB_ACTIVE_HIGH` | 0 / 1 | 声音 LOW、灯 HIGH 有效 |
| `AVOID_STARTUP_SELF_TEST` / `AVOID_SELF_TEST_MS` | 1 / 300 | 启动自检 / 每通道时长 ms |
| `AVOID_DIAGNOSTIC_MEASURE_ALWAYS` | 1 | 始终测距并将测距故障显式显示 |
| `AVOID_IR_STATIC_WARN_MS` | 15000 | 红外恒定提示累计时间 ms，不是故障判定 |
| `AVOID_THRESHOLD_MM` | 200 | 报警严格小于此值 |
| `AVOID_POLL_MS` / `AVOID_LOG_MS` | 100 / 1000 | 轮询休眠 / 日志累计间隔 ms |
| `AVOID_ECHO_TIMEOUT_US` / `AVOID_TIMER_PERIOD_US` | 25000 / 100000 | 边沿超时 / 定时器周期 µs |
| `AVOID_MAX_POLLS` | 200000 | 单次等待最大轮询次数 |
| TRIG LOW / HIGH（固定） | >= 2 / >= 12 us | 先确认 ECHO LOW，再触发并等待双边沿 |
| 有效脉宽 / 距离（固定） | 116–23200 us / 20–4000mm | 闭区间；距离 = `(pulse_us * 10 + 29) / 58` |

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。