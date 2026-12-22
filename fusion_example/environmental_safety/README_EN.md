# Environmental Safety Monitor Demo

## Overview

This example combines a KY-026 analog flame input, AHT20, active buzzer, and RGB LED.
Independent UniRTOS sensor and monitor tasks provide graded indications and fault reporting.

## Modules

| Module | Function | Constraint |
| --- | --- | --- |
| KY-026 | Flame condition from AO voltage | ADC1, not DO; assumes voltage rises with flame intensity; calibrate for the module |
| AHT20 | Temperature escalates alarms; humidity is logged | Address `0x38`, software I2C; invalid humidity invalidates the entire sample |
| Active buzzer | Slow/fast beeps | Active LOW; passive buzzers are unsupported |
| RGB LED | Normal, danger, severe, fault | Active HIGH/common-cathode by default |

High temperature alone does not alarm when flame input is valid and inactive.
Recovery is automatic; no manual reset or manually cleared latch is implemented.

## Wiring

Disconnect power before wiring and share ground. PIN numbers are SDK physical pins, not GPIO indices.

| Module | Signal | Board connector / SDK pin |
| --- | --- | --- |
| KY-026 | AO, not DO | A1 / ADC1 |
| AHT20 | SDA / SCL | D3 / PIN22, D4 / PIN23 |
| Active buzzer | S | D9 / PIN67 |
| RGB LED | R / G / B | D13 / PIN49, D12 / PIN62, D10 / PIN64 |
| All modules | GND | Board GND |
| All modules | Power | Per module specifications, with 3.3 V-compatible signals |

Never connect 5 V directly to GPIO/ADC; pull SDA/SCL up to 3.3 V, typically through 4.7 kohm each.
Use a driven active buzzer module; connect the default RGB common cathode to GND with current limiting on each channel.

## Quick Start

### 1. Development Environment

Follow the [UniRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare the UniRTOS CLI, SDK, board, flashing tools, and logging connection.
[env_config.json](env_config.json) selects `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/environmental_safety
```

### 3. Project Structure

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

### 4. Build the Project

Run from this demo directory in PowerShell:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
[ENV] ADCValid=1 mV=300 Flame=0 AHTValid=1 TempTenths=300 RHTenths=500 AgeMs=100 Hot=0 Mode=NORMAL Fault=0 Beep=0 OutputOK=0xf
[ENV] ADCValid=1 mV=600 Flame=1 AHTValid=1 TempTenths=360 RHTenths=500 AgeMs=100 Hot=1 Mode=SEVERE Fault=0 Beep=1 OutputOK=0xf
[ENV] Output failure; indication is not guaranteed
```

## Code Overview

### Workflow

```text
environmental_safety_init() -> check pin conflicts, GPIO voltage, mutex
  -> monitor_task(): initialize outputs OFF, then start aht_task()
  -> ADC read + AHT snapshot -> environment_alarm_update()
  -> Write outputs independently, log state, wait 100 ms
Independent aht_task(): initialize/read/publish, wait 2000 ms after each attempt
```

| Condition | Mode | RGB | Buzzer |
| --- | --- | --- | --- |
| No flame, sensors valid | NORMAL | Green | Off |
| Flame, no confirmed high temperature (including unavailable AHT) | DANGER | Steady yellow (red + green) | 500 ms on/off |
| Flame and high temperature (including conditions retained during faults) | SEVERE | Red, 100 ms on/off | 100 ms on/off |
| Sensor fault or no AHT sample at startup, with no retained flame | FAULT | Blue, 500 ms on/off | 500 ms on/off |
| Flame hysteresis: valid value >500 mV asserts, <=400 mV clears; hold between | Classified as above | By mode | By mode |
| Heat hysteresis: valid value >35.0 C asserts, <=33.0 C clears; hold between | Classified as above | By mode | By mode |

Invalid ADC data retains confirmed flame; invalid/stale AHT data retains confirmed heat; only valid clear readings reset them.
Mode priority is SEVERE > DANGER > FAULT > NORMAL; the fault flag can coexist with danger modes.

### Main APIs

| Function / macro | Responsibility |
| --- | --- |
| `environmental_safety_init()` / `check_pin_map()` | Startup and duplicate PIN/GPIO mapping checks |
| `monitor_task()` / `aht_task()` | ADC/output polling and independent AHT sampling; reinitialize AHT on the next attempt after failure |
| `environment_alarm_reset()` | Clear conditions and set initial mode FAULT |
| `environment_alarm_update()` | Validity, hysteresis, mode priority, pulses; temperature -40.0..85.0 C, humidity 0..100.0 %RH |
| `aht20_soft_i2c_init()` / `aht20_soft_i2c_read()` | Bus recovery, reset, calibration, busy polling, CRC, conversion |
| `qosa_mutex_try_lock()` | Short-held sample snapshot, never locked across bus transactions; lock failure invalidates this cycle's sample |
| `UNIRTOS_APP_EXPORT` | Register `environmental_safety_init()` at priority 700 |

## Configuration

Parameters: [main/inc/environment_config.h](main/inc/environment_config.h).
Types: [main/inc/environment_alarm.h](main/inc/environment_alarm.h).

| Parameter | Default |
| --- | --- |
| `ENV_FLAME_ADC` / `ENV_FLAME_SCALE` | ADC1 / `QOSA_ADC_SCALE_LEVEL_2` |
| `ENV_FLAME_HIGH_MV` / `ENV_FLAME_CLEAR_MV` | 500 / 400 mV |
| `ENV_ADC_MAX_MV` | 3300 mV (software validity upper bound; lower bound 0 mV) |
| `ENV_TEMP_HIGH_TENTHS` / `ENV_TEMP_CLEAR_TENTHS` | 350 / 330, or 35.0 / 33.0 C |
| `ENV_AHT_SDA_PIN` / `ENV_AHT_SCL_PIN` | 22 / 23 |
| `ENV_BUZZER_PIN` / `ENV_BUZZER_ACTIVE_HIGH` | 67 / 0 (active LOW) |
| `ENV_RED_PIN` / `ENV_GREEN_PIN` / `ENV_BLUE_PIN` | 49 / 62 / 64 |
| `ENV_RGB_ACTIVE_HIGH` | 1 (active HIGH) |
| `ENV_POLL_MS` / `ENV_AHT_INTERVAL_MS` | 100 / 2000 |
| `ENV_AHT_STALE_MS` / `ENV_LOG_MS` | 5000 / 1000; samples expire after about 50 accumulated monitor polls, not wall-clock time |

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please submit changes as follows:

- Perform basic validation before submitting: env-setup, build, clean.
- Use a clear commit message describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through Issues or Pull Requests.