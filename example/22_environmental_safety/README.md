# 环境安全监测 Demo

## 概述

本示例融合 KY-026 模拟火焰输入、AHT20、有源蜂鸣器和 RGB LED。
UniRTOS 通过独立采样任务及监控任务实现分级提示和故障状态报告。

## 模块介绍

| 模块 | 功能 | 约束 |
| --- | --- | --- |
| KY-026 | AO 电压判断火焰条件 | ADC1，不使用 DO；假定电压随火焰增强而升高，需按模块校准 |
| AHT20 | 温度参与报警升级，湿度仅记录 | 地址 `0x38`，软件 I2C；无效湿度使整条样本无效 |
| 有源蜂鸣器 | 慢速/快速蜂鸣 | 默认低电平有效，不支持无源蜂鸣器 |
| RGB LED | 正常、危险、严重、故障指示 | 默认高电平有效，共阴极 |

高温本身在火焰输入有效且未触发时不报警。
系统自动恢复，无需手动复位，也没有手动锁存解除机制。

## 连接示例

断电接线，所有模块共地。PIN 是 SDK 物理编号，不是 GPIO 编号。

| 模块 | 信号 | 开发板连接器 / SDK 引脚 |
| --- | --- | --- |
| KY-026 | AO（非 DO） | A1 / ADC1 |
| AHT20 | SDA / SCL | D3 / PIN22，D4 / PIN23 |
| 有源蜂鸣器 | S | D9 / PIN67 |
| RGB LED | R / G / B | D13 / PIN49，D12 / PIN62，D10 / PIN64 |
| 各模块 | GND | 开发板 GND |
| 各模块 | 电源 | 按模块规格供电，信号必须兼容 3.3 V |

GPIO/ADC 不可直接接入 5 V；SDA/SCL 各上拉到 3.3 V，典型 4.7 kohm。
蜂鸣器使用带驱动的有源模块；RGB 默认公共阴极接 GND，各路限流。

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡与烧录/日志环境。
[env_config.json](env_config.json) 指定 `EG800ZCN_LA`、SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/environmental_safety
```

### 3. 项目结构

```text
environmental_safety/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/environment_config.h
|   |-- inc/environment_alarm.h
|   |-- inc/aht20_soft_i2c.h
|   |-- inc/include.h
|   |-- src/main.c
|   |-- src/environment_alarm.c
|   `-- src/aht20_soft_i2c.c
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
[ENV] ADCValid=1 mV=300 Flame=0 AHTValid=1 TempTenths=300 RHTenths=500 AgeMs=100 Hot=0 Mode=NORMAL Fault=0 Beep=0 OutputOK=0xf
[ENV] ADCValid=1 mV=600 Flame=1 AHTValid=1 TempTenths=360 RHTenths=500 AgeMs=100 Hot=1 Mode=SEVERE Fault=0 Beep=1 OutputOK=0xf
[ENV] Output failure; indication is not guaranteed
```

## 代码概览

### 工作流程

```text
environmental_safety_init() -> 检查引脚冲突、GPIO 电压和互斥量
  -> monitor_task()：输出初始化为 OFF，再创建 aht_task()
  -> 每轮 ADC 读取 + AHT 快照 -> environment_alarm_update()
  -> 各输出独立写入，记录状态，等待 100 ms
aht_task() 独立进行初始化/测量/发布，每次尝试后等待 2000 ms
```

| 条件 | 模式 | RGB | 蜂鸣器 |
| --- | --- | --- | --- |
| 无火焰，传感器有效 | NORMAL | 绿色 | 关闭 |
| 火焰成立，未确认高温（含 AHT 不可用） | DANGER | 黄色常亮（红+绿） | 500 ms 开/500 ms 关 |
| 火焰与高温均成立（含故障时保留的条件） | SEVERE | 红色 100 ms 开/关 | 100 ms 开/关 |
| 传感器故障或启动无 AHT 样本，未保留火焰条件 | FAULT | 蓝色 500 ms 开/关 | 500 ms 开/关 |
| 火焰滞回：有效值 >500 mV 置位，<=400 mV 清除，其间保持 | 按上述条件分级 | 随模式 | 随模式 |
| 高温滞回：有效值 >35.0 C 置位，<=33.0 C 清除，其间保持 | 按上述条件分级 | 随模式 | 随模式 |

ADC 无效不清除已确认火焰，AHT 无效/过期不清除已确认高温；仅有效清除读数解除。
模式优先级为 SEVERE > DANGER > FAULT > NORMAL，故障标志可与危险模式同时存在。

### 主要 API

| 函数 / 宏 | 职责 |
| --- | --- |
| `environmental_safety_init()` / `check_pin_map()` | 启动注册入口，检查 PIN/GPIO 重复映射 |
| `monitor_task()` / `aht_task()` | ADC/输出轮询与独立温湿度采样；AHT 失败后下轮重新初始化 |
| `environment_alarm_reset()` | 清零条件，初始模式设为 FAULT |
| `environment_alarm_update()` | 有效性、滞回、模式优先级及脉冲；温度 -40.0..85.0 C、湿度 0..100.0 %RH |
| `aht20_soft_i2c_init()` / `aht20_soft_i2c_read()` | 总线恢复、复位、校准、忙轮询、CRC 与转换 |
| `qosa_mutex_try_lock()` | 获取短时共享样本快照，不跨总线交易持锁；取锁失败使本轮样本无效 |
| `UNIRTOS_APP_EXPORT` | 优先级 700 注册 `environmental_safety_init()` |

## 配置说明

参数见 [main/inc/environment_config.h](main/inc/environment_config.h)，类型见
[main/inc/environment_alarm.h](main/inc/environment_alarm.h)。

| 参数 | 默认值 |
| --- | --- |
| `ENV_FLAME_ADC` / `ENV_FLAME_SCALE` | ADC1 / `QOSA_ADC_SCALE_LEVEL_2` |
| `ENV_FLAME_HIGH_MV` / `ENV_FLAME_CLEAR_MV` | 500 / 400 mV |
| `ENV_ADC_MAX_MV` | 3300 mV（软件有效性上限，下限 0 mV） |
| `ENV_TEMP_HIGH_TENTHS` / `ENV_TEMP_CLEAR_TENTHS` | 350 / 330，即 35.0 / 33.0 C |
| `ENV_AHT_SDA_PIN` / `ENV_AHT_SCL_PIN` | 22 / 23 |
| `ENV_BUZZER_PIN` / `ENV_BUZZER_ACTIVE_HIGH` | 67 / 0（低有效） |
| `ENV_RED_PIN` / `ENV_GREEN_PIN` / `ENV_BLUE_PIN` | 49 / 62 / 64 |
| `ENV_RGB_ACTIVE_HIGH` | 1（高有效） |
| `ENV_POLL_MS` / `ENV_AHT_INTERVAL_MS` | 100 / 2000 |
| `ENV_AHT_STALE_MS` / `ENV_LOG_MS` | 5000 / 1000；样本按约 50 次累计监控轮询过期，非墙钟计时 |

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。