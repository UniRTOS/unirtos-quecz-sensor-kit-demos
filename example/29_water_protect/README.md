# 水位与倾斜提示 Demo

## 概述

本示例在 UniRTOS 上融合模拟水位传感器、KY-020 倾斜开关和有源蜂鸣器。
仅水位高时输出串口提示，水位高且倾斜时快速蜂鸣，输入故障时慢速蜂鸣。
不需要额外 LED，没有水泵、阀门、继电器或断电输出。

## 模块介绍

| 模块 | 功能 | 约束 |
| --- | --- | --- |
| 模拟水位传感器 | S/AO 电压经 ADC1 采集 | 默认假设水位越高电压越高 |
| KY-020 | 检测倾斜 | 内部上拉，默认低电平表示倾斜 |
| 有源蜂鸣器模块 | 风险与故障提示 | 默认低电平发声，需合适驱动 |
| EG800ZCN_LA 开发板 | 周期读取、分类和日志 | 无自动切断输出 |

水位判断采用电压滞回，不是标定后的水深测量。
倾斜使用稳定样本确认；报警自动解除，没有锁存或手动复位。

## 连接示例

断电后连接并共地。PIN 是 SDK 物理编号，不是 GPIO 编号。

| 模块 | 信号 | 开发板连接器 / SDK 引脚 |
| --- | --- | --- |
| 模拟水位传感器 | S / AO | A1 / ADC1 |
| KY-020 | S / 数字输出 | D3 / PIN22，内部上拉 |
| 有源蜂鸣器 | S / 控制 | D9 / PIN67，低电平发声 |
| 各模块 | GND | 开发板 GND |
| 各模块 | 电源 | 按模块规格供电，优先使用兼容 3.3 V 的传感器 |

信号须兼容 3.3 V，不可直接接入 5 V；使用带驱动的有源蜂鸣器，不支持无源蜂鸣器。
仅将探头指定区域接触水，保持连接器与电子器件干燥。

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡和烧录/日志环境。
[env_config.json](env_config.json) 指定 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/water_protect
```

### 3. 项目结构

```text
water_protect/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/water_config.h
|   |-- inc/water_protect.h
|   |-- inc/include.h
|   |-- src/main.c
|   `-- src/water_protect.c
|-- README.md
`-- README_EN.md
```

### 4. 构建项目

在本 demo 目录的 PowerShell 执行：

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. 日志展示

```text
[WATER] tilt_active_high=0 buzzer_active_high=0; high-only=log, high+tilt=fast beep, fault=slow beep
[WATER] ADCValid=1 mV=1800 High=1 TiltValid=1 TiltRaw=1 Tilted=0 Mode=HIGH_WATER Beep=0 WriteOK=1
[WATER] ADCValid=1 mV=1800 High=1 TiltValid=1 TiltRaw=0 Tilted=1 Mode=SPILL_RISK Beep=1 WriteOK=1
[WATER] Buzzer unavailable; alarm delivery is not guaranteed
```

## 代码概览

### 工作流程

```text
water_protect_init() -> 创建 water_task()
  -> setup_gpio()：设置电压、先初始化蜂鸣器关闭，再初始化倾斜输入
  -> water_protect_reset()：初始 FAULT，水位未置高
  -> ADC 配置/读取 + 倾斜读取 -> water_protect_update()
  -> 写蜂鸣器、打印诊断、等待 20 ms -> 循环
```

| 高水位 | 已确认倾斜 | 模式 | 蜂鸣器 |
| --- | --- | --- | --- |
| 否 | 否 | NORMAL | 关闭 |
| 否 | 是 | NORMAL | 关闭 |
| 是 | 否 | HIGH_WATER | 关闭，仅串口提示 |
| 是 | 是 | SPILL_RISK | 100 ms 开 / 100 ms 关 |
| ADC 无效或倾斜未确认/无效 | 任意 | FAULT | 500 ms 开 / 500 ms 关 |

倾斜候选值需累计 60 ms 稳定样本，启动及读取失败后的恢复也需要确认，期间为 FAULT 慢鸣。
已确认倾斜变化时保留旧值直至新候选确认；读取失败立即使确认无效。
恢复竖直后 SPILL_RISK 降为 HIGH_WATER；水位达到清除阈值后回到 NORMAL。

### 主要 API

| 函数 / 宏 | 职责 |
| --- | --- |
| `water_protect_init()` | 防止重复创建，创建栈 4096、普通优先级任务 |
| `setup_gpio()` | 电压、PIN 映射、引脚冲突、方向、上下拉和初始输出 |
| `water_task()` | ADC 配置失败逐轮重试、采样、控制调用、蜂鸣器写入与日志 |
| `water_protect_reset()` | 清零状态并设初始 FAULT，水位初始为非高水位 |
| `water_protect_update()` | 输入故障优先为 FAULT，保留内部水位滞回但不沿用旧倾斜；计算模式与脉冲 |
| `qosa_adc_ioctl()` / `qosa_adc_get_volt()` | 配置 ADC 量程、读取毫伏值 |
| `UNIRTOS_APP_EXPORT` | 优先级 700 注册 `water_protect_init()` |

## 配置说明

参数集中在 [main/inc/water_config.h](main/inc/water_config.h)。

| 参数 | 默认值 | 含义 |
| --- | --- | --- |
| `WATER_ADC_CHANNEL` / `WATER_ADC_SCALE` | ADC1 / `QOSA_ADC_SCALE_LEVEL_2` | 读取值已是毫伏，不换算水深 |
| `WATER_HIGH_MV` / `WATER_CLEAR_MV` | 1800 / 1500 mV | 有效样本 >=1800 置高，<=1500 清除，1500 < mV < 1800 保持 |
| `WATER_MAX_MV` | 3300 | 软件有效范围 0..3300 mV |
| `WATER_TILT_PIN` / `WATER_TILT_ACTIVE_HIGH` | 22 / 0 | 低电平表示倾斜，按实际安装方向确认极性 |
| `WATER_TILT_PULL` | `QOSA_GPIO_PULL_UP` | 倾斜输入内部上拉 |
| `WATER_BUZZER_PIN` / `WATER_BUZZER_ACTIVE_HIGH` | 67 / 0 | 低电平发声 |
| `WATER_POLL_MS` / `WATER_TILT_DEBOUNCE_MS` | 20 / 60 | 轮询与稳定样本累计时间，单位 ms；实际周期另含 ADC/调度耗时 |
| `WATER_ALARM_HALF_MS` / `WATER_FAULT_HALF_MS` | 100 / 500 | 风险/故障蜂鸣半周期，单位 ms |
| `WATER_LOG_MS` | 1000 | 日志名义间隔，单位 ms |

阈值需按实际水位电压校准；若电压方向相反，需修改比较逻辑，不能只改阈值。

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。