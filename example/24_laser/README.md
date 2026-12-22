# 激光触摸控制 Demo

## 概述

本示例通过 KY-036 触摸输入控制 KY-008 模块或兼容驱动器的使能输出。
**当前为 TOUCH ONLY 模式，障碍物保护已禁用。** KY-032 仅作诊断，不参与开关决策。
遮挡、红外抖动、KY-032 读取失败或初始化失败，都不会阻止或关闭输出。

- 软件默认请求关闭，没有启动闪光或自动发光自检。
- 上电后先稳定释放 60ms，再持续触摸 60ms，才请求开启。
- 必须持续触摸；不是触摸一次切换开关。释放在下一次采样时请求关闭，无关闭消抖。
- 触摸读取失败立即清除资格并请求关闭，恢复后须重新释放再触摸。
- 输出写入失败锁定至重启，并持续尝试关闭；实际输出可能未知，必须断开激光电源。

## 模块介绍

| 模块 | 用途 | 当前默认行为 |
| --- | --- | --- |
| KY-036 | 持续触摸输入 | DO 高有效，下拉；极性仍须实物校准 |
| KY-008 或兼容驱动 | 控制负载 | PIN49 高为开、低为关 |
| KY-032 | 红外诊断 | OUT 低表示遮挡，上拉；不提供保护 |

## 连接示例

断电后连接，所有模块共地。下表为 SDK 物理 PIN，不是 GPIO 索引；D 标识按板卡版本核对。

| 模块信号 | SDK PIN | Quecduino 排针 | 当前极性/上下拉 |
| --- | --- | --- | --- |
| KY-036 DO，不是 AO | 22 | D3 | HIGH=触摸，内部下拉 |
| KY-032 OUT，不是 EN | 23 | D4 | LOW=遮挡，内部上拉，仅诊断 |
| KY-008 控制/驱动使能 | 49 | D13 | HIGH=ON，LOW=OFF |

GPIO 配置为 3.3V，5V 输入须转换电平；确认 S 脚功能，使用合适恒流驱动及外部默认关闭偏置，不由 GPIO 给裸激光二极管供电。
先断开激光负载用带限流电阻的 LED 验证，封闭光路，勿照射眼睛和反射面。
本软件不是安全联锁，不保证最大关断延迟或上掉电期间关闭；保留手动断电手段，软件 OFF 不等于电源隔离。

## 快速上手

### 1. 开发环境搭建

参考 [UNIRTOS 快速入门](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html)。
准备 UniRTOS CLI、SDK、板卡和烧录/日志环境。
[env_config.json](env_config.json) 指定模块 `EG800ZCN_LA` 和 SDK `1.0.6`。

### 2. 代码拉取

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/laser
```

### 3. 项目结构

```text
laser/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/laser_config.h
|   |-- inc/laser_interlock.h
|   |-- src/laser_interlock.c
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
[LASER] TOUCH ONLY, obstacle protection DISABLED: touch_active_high=1 output_active_high=1
[LASER] Release first; OFF has no debounce; poll=10ms, not a safety-rated interlock
[LASER] Armed: release qualified; waiting for held touch on PIN22
[LASER] TouchValid=1 TouchRaw=1 Touched=1 IRValid=1 IRRaw=0 Blocked=1 Armed=1 RequestOn=1 WriteOK=1 Lockout=0
[LASER] Reason=ON ClearMs=60 ReleaseMs=0 TouchMs=60 TouchEdges=1 IREdges=0
```

## 代码概览

### 工作流程

```text
laser_demo_init() 自动注册启动
	-> 设置电压，创建普通优先级、4096 字节栈任务
	-> setup_hardware() 先初始化关闭态输出，再初始化触摸与红外诊断
	-> 读取触摸 -> 累计释放/触摸资格 -> 写输出并记录日志
	-> 休眠 10ms -> 下一轮；资格时间按采样累计
KY-032 仅诊断，不参与开启或关闭决策
```

| 条件 | 状态 / 输出请求 |
| --- | --- |
| 启动或触摸故障恢复后 | 先稳定释放 60ms，再稳定触摸 60ms 才开启 |
| 已取得资格且持续触摸 | 保持开启，不是触摸切换模式 |
| 释放或触摸读取失败 | 当轮请求关闭，无关闭消抖；读失败清空资格 |
| KY-032 遮挡、抖动、读取或初始化失败 | 仅影响诊断，不阻止或关闭输出 |
| 输出写失败 | 锁定至重启，每轮重试 OFF；实际输出未知时断开激光电源 |
| 输出或触摸初始化失败 | 尝试关闭并退出任务 |
| 电压、输出/触摸映射或相关初始化失败 | 阻止运行，修复后重启 |

### 主要 API

| 函数或宏 | 作用 |
| --- | --- |
| `laser_interlock_reset()` | 清除开启请求、资格与累计时间 |
| `laser_interlock_update()` | 触摸持续使能状态机；当前不使用 obstacle 参数 |
| `setup_hardware()` | 设置电压、映射与冲突检查、关闭态输出及输入初始化 |
| `write_laser()` | 写入使能；失败时锁定并立即再尝试 OFF |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | 采样输入和写输出 |
| `UNIRTOS_APP_EXPORT` | 以优先级 700 注册 laser_interlock 启动入口 |

## 配置说明

配置集中于 [main/inc/laser_config.h](main/inc/laser_config.h)。

| 配置 | 当前值 | 含义 |
| --- | --- | --- |
| `LASER_TOUCH_PIN` / `LASER_OBSTACLE_PIN` / `LASER_OUTPUT_PIN` | 22 / 23 / 49 | 触摸、诊断、控制输出 |
| `LASER_TOUCH_ACTIVE_HIGH` | 1 | 暂定 HIGH=触摸，可由构建定义覆盖 |
| `LASER_TOUCH_PULL` | `QOSA_GPIO_PULL_DOWN` | 暂定输入下拉，可独立覆盖 |
| `LASER_ACTIVE_HIGH` | 1 | HIGH=开、LOW=关 |
| `LASER_POLL_MS` / `LASER_QUALIFY_MS` | 10 / 60 | 轮询休眠与资格累计阈值 |
| `LASER_LOG_MS` | 1000 | 周期日志累计间隔，重要状态变化也记录 |

触摸极性按实物确认：在激光断电时测量释放和触摸电平；若为低有效，设置极性 0 并选择合适上拉/默认无效偏置。

## 论坛社区

[点此进入](https://forumschinese.quectel.com/c/66-category/66)

## 贡献指南

欢迎参与共建，建议按以下方式提交：

- 提交前先执行一次基础验证：env-setup、build、clean。
- 使用清晰的提交说明，描述改动目的、影响范围和验证结果。
- 新增功能或行为变化时，同步更新 README 与相关文档。
- 通过 Issue 或 Pull Request 提交问题修复与功能改进。