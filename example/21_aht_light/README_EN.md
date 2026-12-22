# Temperature and Humidity Comfort Light Demo

## Overview

This example uses an AHT20 and an RGB LED to indicate high temperature and humidity.
UniRTOS automatically starts separate sensor and LED tasks.
Green indicates normal readings, red high temperature, and blue high humidity.
Distinct flashing patterns indicate simultaneous high readings and sensor faults.

## Modules

| Module | Purpose | Notes |
| --- | --- | --- |
| AHT20 | Temperature and relative humidity | Software I2C, 7-bit address `0x38` |
| RGB LED | Classification and faults | Active HIGH by default |
| EG800ZCN_LA board | GPIO, tasks, logging | SDK PIN numbers mapped to GPIOs |

The driver uses reset `0xBA`, calibration `0xBE 0x08 0x00` when needed, and measurement `0xAC 0x33 0x00`.
Reads check busy status, calibration, and CRC-8 (polynomial `0x31`, initial value `0xFF`).
Classification uses temperature in 0.1 degrees C and humidity in 0.1 %RH.

## Wiring

Disconnect power before wiring and share ground between all modules and the board.

| Peripheral signal | Board SDK PIN / connection |
| --- | --- |
| RGB R / G / B | PIN49 / PIN62 / PIN64, each with current limiting |
| RGB common terminal | GND for the default common-cathode LED |
| AHT20 SDA / SCL | PIN22 / PIN23 |
| AHT20 VCC | Supply per module specifications; verify logic compatibility |
| AHT20 GND | GND |

## Quick Start

### 1. Development Environment

Follow the [UniRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare the UniRTOS CLI, SDK, board, flashing tools, and log connection.
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/aht_light
```

### 3. Project Structure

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

### 4. Build the Project

Run from this demo directory in PowerShell:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
AHT20 software I2C: SDA=PIN22 SCL=PIN23 address=0x38
[AHT20] Temperature: 25.0 C | Humidity: 50.0 %RH | State: 0 | Expected LED: GREEN
AHT20 failed: check pin mapping, power and SDA/SCL pull-ups; retrying
```

## Code Overview

### Workflow

```text
comfort_light_init() is automatically registered at startup
  -> Request 3.3 V GPIO voltage, initialize RGB, create LED task
  -> Create AHT20 task; initial state is sensor error
  -> Initialize/read -> classify or fault -> wait 2000 ms -> repeat
Independent led_task() updates the pattern every 250 ms
```

| Condition with valid readings | State | Pattern |
| --- | --- | --- |
| Temperature <= 28.0 C and humidity <= 70.0 %RH | 0 | Steady green |
| Temperature > 28.0 C only | 1 | Steady red |
| Humidity > 70.0 %RH only | 2 | Steady blue |
| Both strictly above limits | 3 | Purple/red alternating every 250 ms |
| Initialization or measurement fails | 4 | Yellow/off alternating every 250 ms |

### Main APIs

| Function / macro | Responsibility |
| --- | --- |
| `comfort_light_init()` | GPIO setup and creation of `comfort_led` and `comfort_aht20` |
| `comfort_light_classify()` | Strict greater-than classification without hysteresis |
| `rgb_init()` / `rgb_set()` | Channel setup, polarity-aware output, failure logging |
| `sensor_task()` / `led_task()` | Independent measurement and LED updates |
| `aht20_soft_i2c_init()` | Pin setup, bus recovery, reset, calibration checks |
| `aht20_soft_i2c_read()` | Measurement, busy/CRC checks, fixed-point conversion |
| `UNIRTOS_APP_EXPORT` | Register `comfort_light_init()` at priority 700 |

## Configuration

Settings are in [main/inc/comfort_light.h](main/inc/comfort_light.h).

| Setting | Default | Meaning |
| --- | --- | --- |
| `COMFORT_RGB_RED_PIN/GREEN_PIN/BLUE_PIN` | 49 / 62 / 64 | RGB SDK PINs |
| `COMFORT_RGB_COMMON_ANODE` | 0 | Active HIGH by default |
| `COMFORT_AHT20_SDA_PIN/SCL_PIN` | 22 / 23 | Software-I2C SDK PINs |
| `COMFORT_TEMP_MAX_TENTHS` | 280 | 28.0 C temperature limit |
| `COMFORT_HUM_MAX_TENTHS` | 700 | 70.0 %RH humidity limit |
| `COMFORT_SAMPLE_INTERVAL_MS` | 2000 | Wait after each sample attempt |
| `COMFORT_LED_INTERVAL_MS` | 250 | LED update interval |

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please submit changes as follows:

- Perform basic validation before submitting: env-setup, build, clean.
- Use a clear commit message describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through Issues or Pull Requests.