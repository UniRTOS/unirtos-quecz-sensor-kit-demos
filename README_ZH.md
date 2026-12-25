# QuecZ 入门级传感器实验套件

### **产品介绍**

![](media/俯视图.jpg)

这是一款由EG800Z系列QuecZ开发板与二十余种传感器及执行器深度融合打造的入门级实验套件。

QuecZ入门级传感器实验套件，是专为初学者、创客及教育领域量身定制的一站式开发平台。它完美继承了Arduino开源硬件的易用基因，并创新性地集成了移远通信（Quectel）领先的蜂窝网络技术，让您的物联网构想摆脱繁琐配置，轻松照进现实。

**产品特点**

- **物联网开发**：不同于传统的 Arduino Uno，本套件内置网络通信能力，让你写的代码可以直接连接互联网，无需依赖电脑或额外的 WiFi 模块。
- **工业级稳定性**：采用移远通信 (Quectel) 工业级模组，适应 -35℃ 到 85℃ 的宽温工作环境，不仅适合学习，也适合工业原型验证。
- **传感器丰富**：多达数十种传感器外设供用户学习使用，丰富的硬件组合能完美还原真实的物联网开发需求。

> !! 本仓库收录 QuecZ 入门级传感器实验套件搭配使用的基于 UniRTOS 开发平台的实验案例。
>
> 更多关于 UniRTOS 平台开发方式，请访问 [UniRTOS文档中心](https://www.quectel.com.cn/unirtos/docs?docs_page=index.html)

### **案例清单**

|      | Module                                                       | 描述                                                         |
| ---- | ------------------------------------------------------------ | ------------------------------------------------------------ |
| 01   | [LED Module](example/01_led/README.md)                       | 基础 IO 输出控制案例，通过高低电平实现 LED 亮灭，是嵌入式入门最基础的数字输出实践。 |
| 02   | [Single Button Module](example/02_key_interrupt/README.md)   | 基础 IO 输入检测案例，实现按键按下 / 松开逻辑，学习按键状态识别。 |
| 03   | [RGB LED Module](example/03_rgb_led/README.md)               | 实现红 / 绿 / 蓝三原色混色。                                 |
| 04   | [Microphone (MIC) Module](example/04_mic/README.md)          | 检测周围环境中的声音强度。                                   |
| 05   | [Buzzer Module](example/05_buzzer/README.md)                 | 蜂鸣器控制案例，可实现固定音调提示音。                       |
| 06   | [Water Level Detection Module](example/06_water_level_detect/README.md) | 电阻式液体检测传感器，检测水位高度、有无水、漏水报警等场景。 |
| 07   | [Reed Switch Module (KY-025)](example/07_magnetic_reed_switch/README.md) | 干簧管磁感应开关，靠近磁铁时触发通断信号。                   |
| 08   | [Obstacle Detection Module (KY-032)](example/08_Obstacle_Detection_Module/README.md) | 障碍物检测模块是红外反射式数字检测器件，也叫红外避障模块，用于近距离障碍物检测、循迹、避障、限位触发。 |
| 09   | [Mini Reed Switch (KY-021)](example/09_Mini_Magnetic/README.md) | 迷你磁簧，全称迷你磁簧开关（干簧管模块），是一种利用磁场控制通断的无源开关组件，这类磁性感应器件一般作为门磁检测、位置检测、限位触发使用。 |
| 10   | [Photoresistor Module (KY-018)](example/10_photoresistor/README.md) | 光敏电阻传感器是一种能够将光信号转换为电信号的传感器，其阻值会随着光照强度的变化而改变。 |
| 11   | [Flame Detection Module (KY-026)](example/11_flame_detect/README.md) | 火焰检测模块是用于探测火焰 / 明火的传感器模块，通过接收火焰产生的红外光，输出高低电平信号，实现火灾报警、火源检测。 |
| 12   | [Magic Light Cup Module (KY-027)](example/12_Magic_Aura_Module/README.md) | 魔术光环模块（KY‑027）是倾斜感应 + LED 发光二合一数字模块，内置水银开关与高亮 LED，用于倾斜检测、姿态触发、状态指示、创客互动项目。 |
| 13   | [Tilt Switch Module (KY-020)](example/13_Inclination_switch_module/README.md) | 倾斜开关是姿态感应数字开关器件，也被称作滚珠开关、倾倒传感器，常用于倾斜检测、防倒保护、姿态触发、智能报警场景。 |
| 14   | [Ultrasonic Module (HC-SR04)](example/14_Ultrasonic_module/README.md) | 基于声波反射的距离测量传感器，通过发射与接收超声波计算物体距离，常用于小车测距、障碍物检测、液位 / 水位测量场景。 |
| 15   | [Human Touch Module (KY-036)](example/15_Human_body_touch_module/README.md) | 电容式触摸检测传感器，通过人体触碰改变电容信号，实现触摸开关、触摸按键功能，替代传统机械按键提升交互体验。 |
| 16   | [Digital Tube Module (JY005)](example/16_Digital_tube_module/README.md) | 单位数码管模块是数字显示器件，由 7 段发光二极管组成，用于显示 0-9 数字及简单符号，广泛用于计数、计时、状态显示、创客 DIY 场景。 |
| 17   | [Laser Transmitter Module (KY-008)](example/17_Laser_emission_module/README.md) | 激光发射模块通过半导体激光二极管，将电能高效转化为激光发射出去。它广泛用于激光测距、激光雷达、光纤通信、激光指示、红外夜视等场景。 |
| 18   | [Mercury Switch Module (KY-017)](example/18_Mercury_switch_module/README.md) | 水银开关模块，常用于倾斜报警、防倒保护、姿态检测、触发控制场景。 |
| 19   | [Temperature & Humidity Sensor (AHT20)](example/19_temperature_and_humidity_sensor/README.md) | 温湿度传感器作为常见的传感器之一，是一种装有湿敏和热敏元件，能够用来测量温度和湿度的传感器装置。 |
| 20   | [Analog Piezoelectric Vibration Sensor](example/20_piezo_vibration_sensor/README.md) | 模拟压电陶瓷震动传感器是一款用于检测振动、碰撞或者声波的传感器模块。它使用压电陶瓷技术，能够在受到压力或震动时输出相应的模拟信号。 |
| 21   | [Temperature & Humidity Comfort Indicator](example/21_aht_light/README.md) | 温湿度舒适指示灯，直观查看室内环境状态：正常时亮绿灯，温度偏高亮红灯，湿度偏高亮蓝灯，同时超限或传感器故障时以不同闪烁灯效提示。 |
| 22   | [Environmental Safety Monitor](example/22_environmental_safety/README.md) | 环境安全监测小项目，持续关注火焰信号及温湿度变化，通过分级声光提示呈现异常情况，并报告传感器故障，演示多种环境信息的综合判断。 |
| 23   | [Interactive Touch Counter](example/23_interactive_timer/README.md) | 交互式触摸计数器，每次有效触摸使总数加一，并伴随提示音和灯光变色；数码管显示总数的个位，持续按住不会连加，适合体验事件计数与即时反馈。 |
| 24   | [Touch-Controlled Laser](example/24_laser/README.md) | 制作一个按住发光、松手关闭的触摸式激光控制演示，体验触摸输入对输出的实时控制。当前仅由触摸决定开关状态，不提供障碍物遮挡保护。 |
| 25   | [Door & Proximity Alarm](example/25_security/README.md) | 门磁与接近联动报警演示，监测门禁相关状态并以蜂鸣提示异常；状态恢复正常后自动解除报警，适合学习门口监测与输入联动逻辑。 |
| 26   | [Infrared & Ultrasonic Obstacle Alarm](example/26_smart_avoidance/README.md) | 近距离障碍物预警演示，当红外检测到障碍物且本轮有效测距小于 200mm 时发出声光提示，体验双重条件确认的报警逻辑，不涉及车辆运动控制。 |
| 27   | [Smart Touch Night Light](example/27_smart_light/README.md) | 智能触摸夜灯，在暗处触摸一次开灯、再次触摸关灯，环境变亮后自动熄灭；持续按住不会反复切换，演示环境感知与手动控制相结合的照明体验。 |
| 28   | [Tilt & Topple Alarm](example/28_tilt_alarm/README.md) | 物体姿态异常报警演示，区分倾斜与倾倒状态并给出分级声光提示，恢复正常姿态后自动解除报警，适合学习防倾倒监测逻辑，不测量具体角度。 |
| 29   | [Water Level & Tilt Alert](example/29_water_protect/README.md) | 水位与倾斜状态提示演示：水位偏高时输出串口提醒，同时发生倾斜时快速蜂鸣，输入故障时慢速蜂鸣，帮助理解多条件预警逻辑，不执行排水或断电操作。 |

# EG800Z Duino 开发板固件烧录&使用指导

## **硬件准备**

- 一块移远通信提供的pico开发板 (下文以该开发板为例)。
- **USB数据线**（USB-A转USB-C）。
- **PC** (Windows)。

## **软件准备**

- **unirtos-toolchain.exe**：编译工具链安装程序，[点此获取](https://www.quectel.com.cn/download/unirtos-交叉编译工具链)。
- **Python**：用于运行unirtos-cli工具，版本要求3.9及更高版本。
- **Git**：unirtos-cli使用该工具拉取SDK、库源码等，版本要求2.20及更高版本。
- **unirtos-cli**：UniRTOS的命令行工具，用于一键拉取SDK、快速创建工程。
- **USB驱动**：用于PC识别模块的USB枚举口，[点此获取](https://www.quectel.com.cn/download/quectel_windows_usb_drivery_v1-0_cn)。
- **QFlash.exe**：模块固件烧录程序，用于烧录UniRTOS编译生成的固件，[点此获取](https://www.quectel.com.cn/download/qflash_v7-9_cn)。
- **EPAT工具**：芯片厂商提供的日志捕获工具，用于查看模块运行日志以分析应用程序执行情况，[点此获取](https://www.quectel.com.cn/download/epat日志工具)。
- **QCOM工具**：移远通信提供的COM口工具程序，用于执行和验证AT命令，[点此获取](https://www.quectel.com.cn/download/qcom_v1-8_cn)。

在固件编译烧录前需要保证软件环境配置完成，参考[快速上手]([UniRTOS文档中心 | 移远通信-全球物联网整体解决方案供应商](https://www.quectel.com.cn/unirtos/docs?docs_page=快速上手/快速上手.html))



# 创建第一个应用-helloworld

## 查看远程Demo

### 执行命令

打开一个新的PowerShell窗口，执行以下命令：

```PowerShell
unirtos-cli ls-demos
```

执行结果如图：

![](media/hellworld1.png)

### **命令格式与参数说明**

```PowerShell
unirtos-cli ls-demos [-f] [-j] [-d <project-dir>]
```

- **功能描述**：输出远程Demo及其版本列表。
- **参数说明**：

| 参数                | 说明                                                         |
| :------------------ | :----------------------------------------------------------- |
| *-f, --force*       | 强制更新*<unirtos_root>/demos/manifests*（忽略1小时更新间隔） |
| *-j, --json-output* | 添加该参数后，结果将以JSON格式输出                           |
| *-d, --project-dir* | 起始目录。命令会从该目录开始，向上逐级查找*env_config.json*配置文件；如果找到，则使用其中定义的**unirtos_root**路径，否则使用默认路径*~/.unirtos*。 |

## 创建helloworld新工程

### 执行命令

继续在PowerShell窗口执行以下命令：

```PowerShell
unirtos-cli new -r unirtos_helloworld_demos -d E:\unirtos_demos
```

执行完成后，工具将自动从官方Demo仓库下载[helloworld示例](https://github.com/UniRTOS/unirtos_helloworld_demos)，并生成新的项目工程。

执行结果如图：

![](media/helloworld2.png)

![](media/hellworld6.png)

### **命令格式与参数说明**

```PowerShell
unirtos-cli new [-r] <project-name> [-v <version>] [-d <project-dir>] [-f]
```

- **功能描述**：创建一个新的项目，支持两种模式：一种是基于模板创建，另一种是直接基于现有Demo创建。
- **参数说明**：

| 参数                | 默认值        | 说明                                                         |
| :------------------ | :------------ | :----------------------------------------------------------- |
| *project-name*      | 必填          | 项目名称（仅限名称，不可包含路径分隔符），不能与`-r`参数同时使用 |
| *-r, --from-demo*   | 关闭          | 基于远程已有的 Demo 创建项目                                 |
| *-v, --version*     | 省略          | 指定远程Demo的版本（支持 1.0.0、v1.0.0 等格式）。该参数仅可与参数`-r`同时使用；省略时自动选用最新版本 |
| *-d, --project-dir* | .（当前目录） | 指定项目基目录。项目最终会创建在*<project-dir>/<project-name>*路径下 |
| *-f, --force*       | 关闭          | 强制更新*<unirtos_root>/demos/manifests*后再基于Demo创建。该参数仅可与`-r`同时使用 |

## 初始化工程环境

### 执行命令

打开PowerShell窗口，进入创建的**工程目录**（`unirtos-cli new`命令`-d`参数携带的路径），执行以下命令：

```PowerShell
unirtos-cli env-setup
```

执行命令后，unirtos-cli会根据*env_config.json*的默认配置从远程拉取SDK到本地，默认存放路径为`C:``\``Users\<用户名>\.unirtos`。后续拉取相同版本时，将直接复用本地已缓存的SDK，无需再次从远程下载。

命令执行结果如图：

![](media/helloworld3.png)

### 命令格式与参数说明

```PowerShell
unirtos-cli env-setup [-d <project-dir>]
```

- **功能描述**：根据*env_config.json*的配置，拉取指定版本的SDK和所有依赖库到本地存储目录。
- **参数说明**：

| 参数                | 默认值        | 说明                            |
| :------------------ | :------------ | :------------------------------ |
| *-d, --project-dir* | .（当前目录） | 包含*env_config.json*的项目目录 |

## 使用VS Code打开工程

环境拉取完成后，项目目录下会自动生成一个VS Code工作区文件。双击打开该文件，工作区将同时包含当前项目及拉取的SDK，方便使用VS Code开发时直接查看SDK中的函数头文件、附加组件等内容。

![](media/helloworld4.png)

![](media/helloworld5.png)



# 编译固件

## 工程目录结构

### 进入工程目录

进入新创建的工程所在目录。如图：

![](media/build1.png)

### **目录结构说明**

```Plain
unirtos_helloworld_demos-1.0.0/
├── CMakeLists.txt                       // CMake构建脚本
├── env_config.json                      // unirtos-cli使用的环境配置文件
├── hello_world.c                        // 应用源代码
├── README.md                            // 应用说明文档
└── unirtos_hel....code-WorkSpeace       // VS Code项目工作区文件
```

## SDK目录结构

### SDK存放路径

默认路径为*C:\Users\<用户名>\.unirtos*，拉取的SDK位于该路径下的“**sdk**”目录。如图为1.0.1版SDK：

![](media/build2.png)

### **目录结构说明**

```Plain
目录树：
├─cmake                        // CMake相关配置文件
├─qos_applications/            // 用于存放应用示例于业务代码
│  ├─app_init                  // App层初始化相关文件
│  └─unirtos_std               // AT侧相关功能
├─qos_components/              // 系统组件与中间件
│  ├── components/             // 可裁剪功能组件
│  └── system/                 // 系统服务、驱动、协议栈
├─qos_kernel/                  // 存放平台内核适配相关工程
│  └── eigen_718/              // 典型平台适配
└─qos_tools                    // 编译及调试工具
│  └── python/                 // 构建/配置/打包 Python工具
├─build.sh                     // 一键构建脚本
├─CMakeLists.txt               // UniRTOS编译的主CMake工程文件
├─Kconfig                      // 主配置入口，管理宏控依赖及约束条件
└──...
```

## 编译固件

### 执行命令

如果实际使用非EG800ZCN_LA模组，需要修改编译其他实际使用的型号，如“EC800ZCN_LF”。当前指定编译EG800ZCN_LA固件，在工程目录下打开powershell窗口，输入命令：

```PowerShell
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260625
```

在PowerShell窗口执行固件编译命令，等待编译结束后，在日志末尾会提示固件编译结果，编译成功如图所示：

![](media/build3.png)

### 命令格式与参数说明

```PowerShell
unirtos-cli build [-d <project-dir>] [-j <jobs>] [-m <module>] [-v <version>]
```

- **功能描述**：调用UniRTOS工具链编译当前外部应用。
- **参数说明**：

| 参数                | 默认值                  | 优先级                                          | 说明                     |
| :------------------ | :---------------------- | :---------------------------------------------- | :----------------------- |
| *-d, --project-dir* | .（当前命令执行路径）   | —                                               | 项目目录                 |
| *-j, --jobs*        | 4                       | CLI > env_config.build.jobs > 4                 | 并行编译线程数           |
| *-m, --module*      | env_config.build.module | CLI > env_config.build.module                   | 模块名，例如 EG800ZCN_LA |
| *-v, --version*     | 应用根目录名称          | CLI > env_config.build.version > 应用根目录名称 | 固件版本字符串           |

### 固件输出路径

固件包输出路径位于项目目录的“*qos_build\release*”路径下。

![](media/build4.png)



# 烧录固件

## 打开QFlash工具

![](media/start1.png)

## QFlash选择固件

打开QFlash程序，点击“**Load FW Files**”：

![](media/start2.png)

## 选择固件包

选择对应工程目录下*qos_build\release*文件夹中的*.hbinpkg*文件。

![](media/start3.png)

## 打开电脑设备管理器

设备长按电源键开机，打开设备管理器，查看“端口 (COM和LPT)”中的Quectel USB AT Port，记录COM通道号：

![](media/start4.png)

## QFlash选择对应AT COM口

![](media/start5.png)

## 确认是否烧录成功

打开QCOM，选择AT口(通过设备管理器查看)，输入“**AT**”，验证固件是否烧录成功，回复“**OK**”表示成功。

![](media/start6.png)



# 日志调试

## 打开EPAT

![](media/test1.png)

## 连接设备

点击“**Device Communication**”，选择串口设备并点击“**打开**”：

![](media/test2.png)

选择设备管理器中的**Quectel USB DIAG Port**通道，点击“**OK**”查看日志输出：

![](media/test3.png)

## 日志数据库匹配

点击“**Database State**”，选择数据库文件以匹配日志数据库：

![](media/test4.png)

选择*qos_build\release*自定义版本文件夹下的*DBG/comdb.txt*文件，点击“**Update**”：

![](media/test5.png)

## 暂停日志输出

在“**UniLogViewer**”选项卡，点击“**Stop**”停止日志记录：

![](media/test6.png)

## app日志搜索

使用“**Ctrl+F**”搜索“**hello world**”，点击“**Find Previous**”查看**hello world**程序日志：

![](media/test7.png)