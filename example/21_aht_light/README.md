# 温湿度舒适指示灯 Demo

## 概述

本示例使用 AHT20 和 RGB LED 显示温湿度是否超过上限。
UniRTOS 启动后自动创建独立的传感器采样任务和灯效任务。
正常显示绿灯，温度偏高显示红灯，湿度偏高显示蓝灯。
同时超限与传感器故障分别采用不同闪烁灯效。

## 模块介绍

| 模块 | 用途 | 注意事项 |
| --- | --- | --- |
| AHT20 | 温度、相对湿度 | 软件 I2C，7 位地址 `0x38` |
| RGB LED | 分类和故障显示 | 默认高电平点亮 |
| EG800ZCN_LA 开发板 | GPIO、任务、日志 | 使用 SDK PIN 编号映射 GPIO |

AHT20 使用复位 `0xBA`、必要时校准 `0xBE 0x08 0x00`、测量 `0xAC 0x33 0x00`。
读取检查忙标志、校准位和 CRC-8（多项式 `0x31`，初值 `0xFF`）。
温湿度分别以 0.1 摄氏度和 0.1 %RH 为单位分类。

## 连接示例

断电后连接，所有模块与开发板共地。

| 外设信号 | 开发板 SDK PIN / 接法 |
| --- | --- |
| RGB R / G / B | PIN49 / PIN62 / PIN64，各路限流 |
| RGB 公共端 | 默认共阴极接 GND |
| AHT20 SDA / SCL | PIN22 / PIN23 |
| AHT20 VCC | 按模块规格供电，确认逻辑电平兼容 |
| AHT20 GND | GND |

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡和烧录/日志环境。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/aht_light
```

### 3. 项目结构

```text
aht_light/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/comfort_light.h
|   |-- inc/aht20_soft_i2c.h
|   |-- inc/include.h
|   |-- src/main.c
|   `-- src/aht20_soft_i2c.c
|-- tests/run.ps1
|-- tests/src/comfort_light_test.c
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
AHT20 software I2C: SDA=PIN22 SCL=PIN23 address=0x38
[AHT20] Temperature: 25.0 C | Humidity: 50.0 %RH | State: 0 | Expected LED: GREEN
AHT20 failed: check pin mapping, power and SDA/SCL pull-ups; retrying
```

## 代码概览

### 工作流程

```text
comfort_light_init() 自动注册启动
	-> 尝试设置 GPIO 电压 3.3 V，初始化 RGB 并创建灯效任务
	-> 创建 AHT20 采样任务，初始状态为传感器故障
	-> 初始化/测量 -> 分类或故障 -> 等待 2000 ms -> 下一轮
独立 led_task() 每 250 ms 更新灯效
```

| 条件（有效读数） | 状态值 | 灯效 |
| --- | --- | --- |
| 温度 <= 28.0 C 且湿度 <= 70.0 %RH | 0 | 常亮绿色 |
| 仅温度 > 28.0 C | 1 | 常亮红色 |
| 仅湿度 > 70.0 %RH | 2 | 常亮蓝色 |
| 两者均严格超限 | 3 | 紫色/红色每 250 ms 交替 |
| 初始化或测量失败 | 4 | 黄色/熄灭每 250 ms 交替 |

### 主要 API

| 函数 / 宏 | 实际职责 |
| --- | --- |
| `comfort_light_init()` | 初始化 GPIO，创建 `comfort_led`、`comfort_aht20` |
| `comfort_light_classify()` | 用严格大于比较进行无滞回分类 |
| `rgb_init()` / `rgb_set()` | 初始化通道、按极性输出并记录失败 |
| `sensor_task()` / `led_task()` | 独立处理采样和灯效 |
| `aht20_soft_i2c_init()` | 配置引脚、总线恢复、复位与校准检查 |
| `aht20_soft_i2c_read()` | 测量、忙状态与 CRC 检查、定点数据转换 |
| `UNIRTOS_APP_EXPORT` | 以优先级 700 注册 `comfort_light_init()` |


## 配置说明

参数集中在 [main/inc/comfort_light.h](main/inc/comfort_light.h)。

| 配置项 | 默认值 | 含义 |
| --- | --- | --- |
| `COMFORT_RGB_RED_PIN/GREEN_PIN/BLUE_PIN` | 49 / 62 / 64 | RGB SDK PIN |
| `COMFORT_RGB_COMMON_ANODE` | 0 | 默认高电平点亮 |
| `COMFORT_AHT20_SDA_PIN/SCL_PIN` | 22 / 23 | 软件 I2C SDK PIN |
| `COMFORT_TEMP_MAX_TENTHS` | 280 | 温度上限 28.0 C |
| `COMFORT_HUM_MAX_TENTHS` | 700 | 湿度上限 70.0 %RH |
| `COMFORT_SAMPLE_INTERVAL_MS` | 2000 | 每轮采样后等待 |
| `COMFORT_LED_INTERVAL_MS` | 250 | 灯效更新间隔 |


## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。