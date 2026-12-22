# 智能触摸夜灯 Demo

## 概述

本示例组合 KY-018 光敏电阻、KY-036 触摸模块和 LED，实现暗环境下的触摸切换夜灯。
当前是 `TOGGLE` 模式，不是长按点亮，也没有自动超时熄灭计时。

- 暗处先稳定释放，再稳定触摸一次，LED 在开和关之间切换。
- 持续触摸只切换一次，必须再次稳定释放后才能触发下一次切换。
- 亮环境下一次采样即请求关闭，并忽略触摸；不使用 PWM 调光。
- 从亮处进入暗处时持续按住不会自动点亮，需先释放取得触摸资格。
- 启动、传感器故障和亮环境均取消触摸资格，默认 LED 自检关闭。

## 模块介绍

| 模块 | 用途 | 当前默认行为 |
| --- | --- | --- |
| KY-018 | 环境光模拟量 | ADC1 读 mV，假设遮光后电压下降 |
| KY-036 | 数字触摸 | DO 低有效，上拉；不使用 AO |
| LED | 夜灯输出 | PIN49 高有效，初始化为关闭 |

光敏阈值是电压，不是照度 lux；1500/1800mV 需按实物校准，触摸极性也须确认。

## 连接示例

断电后连接，所有模块与开发板共地。

| 模块 | 信号 | 开发板连接 |
| --- | --- | --- |
| KY-018 | S / 模拟输出 | A1 / ADC1 |
| KY-018 | + / VCC | 3.3V |
| KY-018 | - / GND | GND |
| KY-036 | DO | PIN22 / D3 |
| KY-036 | + / VCC | 3.3V |
| KY-036 | G / GND | GND |
| KY-036 | AO | 不连接 |
| 裸 LED | 阳极，经限流电阻 | PIN49 / D13 (CLK) |
| 裸 LED | 阴极 | GND |

PIN22 和 PIN49 为 SDK 物理 PIN，不是 GPIO 索引；D 标识按板卡版本核对，A1 为 ADC1 模拟接口。
GPIO 配置为 3.3V，ADC 使用 `QOSA_ADC_SCALE_LEVEL_2`；核对板卡输入范围，5V 输入须转换电平。
裸 LED 需限流，超过 GPIO 电流额定值的负载使用外部驱动；独立供电的 LED 模块按规格接线，避免灯光直射光敏电阻。

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡和烧录/日志环境。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/smart_light
```

### 3. 项目结构

```text
smart_light/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/night_light_config.h
|   |-- inc/night_light.h
|   |-- src/night_light.c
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
[NIGHT] dark=1500mV bright=1800mV dark_voltage_high=0 mode=TOGGLE debounce=100ms
[NIGHT] Light=1100mV Env=DARK TouchRaw=1 Touch=0 LED=OFF Armed=1 Mode=TOGGLE
[NIGHT] Light=1100mV Env=DARK TouchRaw=0 Touch=1 LED=ON Armed=0 Mode=TOGGLE
[NIGHT] Light=2497mV Env=BRIGHT TouchRaw=0 Touch=1 LED=OFF Armed=0 Mode=TOGGLE
```

## 代码概览

### 工作流程

```text
night_light_init() 自动注册启动
	-> 设置 GPIO 3.3V，初始化关闭态 LED、触摸输入和 ADC 量程
	-> 创建普通优先级、2048 字节栈任务，重置控制器
	-> 可选 led_self_test()：三次亮 500ms / 灭 500ms，默认禁用
	-> 读取 ADC 和触摸 -> 更新滞回、消抖和切换资格 -> 写 LED 与日志
	-> 休眠 50ms -> 下一轮；时间按采样累计
```

| 条件（默认低压为暗） | 状态 / 输出请求 |
| --- | --- |
| 电压 <= 1500mV | 进入暗环境，允许取得触摸资格 |
| 1500mV < 电压 < 1800mV | 保留上一亮暗环境状态，不强制保留灯态 |
| 电压 >= 1800mV | 进入亮环境，关闭 LED 并取消触摸资格 |
| 暗处释放和触摸各稳定 >=100ms | 切换一次 LED；持续触摸不重复切换 |
| 启动、复位或故障恢复 | 默认亮、灯关，须重新满足暗处和释放资格 |
| ADC/GPIO 读失败或电压 <0 / >3300mV | 清空状态、请求关闭，下轮继续读取；0 和 3300mV 不因范围检查报错 |
| LED 写失败 | 记录并在下轮重试当前请求，不锁定、不清空状态；实际输出可能未执行 |
| 电压、GPIO 或 ADC 量程初始化失败 | 不创建任务，修复后重启，无自动重新初始化 |

### 主要 API

| 函数或宏 | 作用 |
| --- | --- |
| `night_light_reset()` | 复位为亮环境、灯关、无触摸资格 |
| `night_light_touch_active()` | 按独立有效极性将原始电平转换为触摸状态 |
| `night_light_update()` | 电压滞回、双向消抖和暗处触摸切换 |
| `configure_gpio()` | 查询映射、选择复用并初始化 GPIO |
| `qosa_adc_ioctl()` / `qosa_adc_get_volt()` | 设置 ADC 量程并读取毫伏值 |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | 读取触摸及写入 LED |
| `UNIRTOS_APP_EXPORT` | 以优先级 700 注册 smart_night_light 入口 |

## 配置说明

所有配置位于 [main/inc/night_light_config.h](main/inc/night_light_config.h)。

| 配置 | 当前值 | 含义 |
| --- | --- | --- |
| `NIGHT_LIGHT_ADC_CHANNEL` / `NIGHT_LIGHT_ADC_SCALE` | `QOSA_ADC1_CHANNEL` / `QOSA_ADC_SCALE_LEVEL_2` | A1 模拟输入 |
| `NIGHT_LIGHT_TOUCH_PIN` / `NIGHT_LIGHT_LED_PIN` | 22 / 49 | 输入和输出物理 PIN |
| `NIGHT_LIGHT_TOUCH_ACTIVE_HIGH` / `NIGHT_LIGHT_TOUCH_PULL` | 0 / `QOSA_GPIO_PULL_UP` | 触摸低有效，上拉独立配置 |
| `NIGHT_LIGHT_LED_ACTIVE_HIGH` / `NIGHT_LIGHT_LED_SELF_TEST` | 1 / 0 | LED 高有效，自检默认关 |
| `NIGHT_LIGHT_DARK_VOLTAGE_HIGH` | 0 | 默认遮光后电压降低 |
| `NIGHT_LIGHT_DARK_THRESHOLD_MV` / `NIGHT_LIGHT_BRIGHT_THRESHOLD_MV` | 1500 / 1800 | 暗/亮阈值，单位 mV |
| `NIGHT_LIGHT_POLL_MS` / `NIGHT_LIGHT_DEBOUNCE_MS` | 50 / 100 | 轮询休眠与消抖累计时间 |
| `NIGHT_LIGHT_LOG_INTERVAL_MS` / `NIGHT_LIGHT_TOUCH_DIAGNOSTIC_MS` | 1000 / 15000 | 日志和无边沿提示累计间隔 |

按遮光与照亮读数选择阈值；默认暗阈值小于亮阈值，若遮光电压升高，设 `NIGHT_LIGHT_DARK_VOLTAGE_HIGH=1` 并使暗阈值大于亮阈值。
高压为暗时，电压 >= 暗阈值置暗、<= 亮阈值置亮，中间保留环境状态；头文件拒绝非法阈值顺序。
按实物设置触摸、LED 极性及合适上下拉；`NIGHT_LIGHT_LED_SELF_TEST=1` 会无视亮环境强制闪灯，正常使用保持 0。

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。