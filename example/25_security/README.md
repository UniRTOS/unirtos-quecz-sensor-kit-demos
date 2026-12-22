# 门磁与接近联动报警 Demo

## 概述

本示例使用 KY-021 门磁、KY-032 红外避障模块和有源蜂鸣器，演示门禁状态联动报警。
系统启动即监测，无布防延迟、报警锁存或手动复位功能。
两路输入各自去抖；恢复正常后自动解除报警。

## 模块介绍

| 模块 | 功能 | 默认有效电平 |
| --- | --- | --- |
| KY-021 | 磁铁远离时表示门打开 | HIGH |
| KY-032 | 检测红外反射障碍物 | LOW |
| 有源蜂鸣器模块 | 直流开关式声音提示 | LOW |

KY-021 默认磁铁靠近为 LOW、远离为 HIGH，须结合实际安装位置校准。
KY-032 不是人体识别器，其他反光物体也可触发。

## 连接示例

断电接线并共地，信号须兼容 3.3V GPIO；蜂鸣器使用带驱动的有源模块。
表中为 SDK PIN，程序运行时查询 GPIO 映射。

| 模块信号 | 物理 PIN | Quecduino 排针 | 说明 |
| --- | --- | --- | --- |
| KY-021 S / 数字输出 | 22 | D3 | 输入上拉，HIGH 表示门开 |
| KY-032 OUT | 23 | D4 | 输入上拉，LOW 表示接近 |
| 蜂鸣器 S / 控制 | 67 | D9 | LOW 响，HIGH 静音 |
| 各模块 VCC | 匹配模块的电源 | 电源排针 | 核实额定电压 |
| 各模块 GND | GND | GND | 必须共地 |

## 快速上手

### 1. 开发环境搭建

安装 UniRTOS CLI、工具链和适用的 USB 驱动，准备 EG800ZCN_LA 开发板。
参考官方[快速上手](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/security
```

### 3. 项目结构

```text
security/
	CMakeLists.txt
	env_config.json
	main/inc/security_config.h
	main/inc/security_alarm.h
	main/src/main.c
	main/src/security_alarm.c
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
[SEC] Started door_open_high=1 IR_active_high=0 buzzer_active_high=0
[SEC] Single=250ms ON/OFF, both=100ms ON/OFF; input failures alarm slowly
[SEC] DoorValid=1 DoorRaw=1 DoorOpen=1 IRValid=1 IRRaw=0 Approach=1 Mode=BOTH_FAST Beep=1 BuzzerReady=1
```

## 代码概览

### 工作流程

```text
security_demo_init() 创建任务
	-> setup_hardware() 设置 3.3V、映射 PIN、输入上拉、蜂鸣器关闭
	-> 每 20ms 读取输入 -> 两路独立累计 60ms 稳定时间
	-> security_alarm_update() 选择模式并更新蜂鸣相位
	-> 写入蜂鸣器 -> 休眠 -> 下一轮；模式变化从响声相位开始
```

| 门打开 / 条件 | 检测到接近 | 日志模式 | 蜂鸣器 / 行为 |
| --- | --- | --- | --- |
| 否 | 否 | CLEAR | 关闭 |
| 是 | 否 | DOOR | 响 250ms / 停 250ms |
| 否 | 是 | APPROACH | 响 250ms / 停 250ms |
| 是 | 是 | BOTH_FAST | 响 100ms / 停 100ms |
| 首次正常输入尚未确认 | 未触发故障 | CLEAR | 静音，状态确认后参与判定 |
| 输入初始化或读取失败 | 任意 | FAULT | 慢鸣；两路重新通过去抖后退出 |
| 全局 3.3V 设置失败 | 任意 | 任务退出 | 不继续监测 |
| 单 PIN 初始化失败 | 任意 | 记录错误 | 其他通道继续；不自动重新初始化 |
| 蜂鸣器不可用 / 写入失败 | 任意 | 记录错误 | 可能无声；写入失败后续重试 |
| 输入断线但仍可读取 | 取决于上拉 | 按读值判定 | 门磁可能报门开，红外可能报无障碍 |

### 主要 API

| 接口 | 用途 |
| --- | --- |
| `security_alarm_reset()` | 清空去抖状态并静音 |
| `security_alarm_update()` | 输入资格判定、模式选择和蜂鸣相位更新 |
| `qosa_get_pin_default_cfg()` | 将物理 PIN 转换为 SDK GPIO 配置 |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | 读取输入 / 写入蜂鸣器 |
| `qosa_task_create()` / `qosa_task_sleep_ms()` | 创建任务 / 轮询休眠 |

## 配置说明

参数集中在 [main/inc/security_config.h](main/inc/security_config.h)。

| 宏 | 默认值 | 含义 |
| --- | --- | --- |
| `SECURITY_DOOR_PIN` / `SECURITY_IR_PIN` / `SECURITY_BUZZER_PIN` | 22 / 23 / 67 | 物理 PIN |
| `SECURITY_DOOR_OPEN_HIGH` | 1 | 门开为 HIGH |
| `SECURITY_IR_ACTIVE_HIGH` | 0 | 红外触发为 LOW |
| `SECURITY_BUZZER_ACTIVE_HIGH` | 0 | 蜂鸣器 LOW 有效 |
| `SECURITY_POLL_MS` / `SECURITY_DEBOUNCE_MS` | 20 / 60 | 轮询 / 独立去抖，累计采样 ms |
| `SECURITY_SINGLE_HALF_MS` / `SECURITY_BOTH_HALF_MS` | 250 / 100 | 单路或故障 / 双路响停半周期，ms |
| `SECURITY_LOG_MS` | 1000 | 周期日志间隔，ms |

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。