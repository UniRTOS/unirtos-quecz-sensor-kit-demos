# Door and Proximity Alarm Demo

## Overview

This example combines a KY-021 magnetic reed switch, a KY-032 obstacle detector,
and an active buzzer to demonstrate a door/proximity alarm.
Monitoring starts immediately, without an arming delay, alarm latch, or manual reset.
Inputs are debounced independently; restoring normal conditions clears the alarm.

## Modules

| Module | Purpose | Default active level |
| --- | --- | --- |
| KY-021 | Magnet away indicates an open door | HIGH |
| KY-032 | Detect reflective obstacles | LOW |
| Active buzzer module | DC-controlled audible indication | LOW |

The default KY-021 assumption is LOW with the magnet near and HIGH with it away.
Check that assumption with the actual module and installed magnet.
KY-032 is not a human-presence classifier; other reflective objects can trigger it.
## Wiring

Wire with power off and common ground; signals must suit 3.3V GPIO, and the active buzzer module must include a driver.
Numbers below are SDK PIN identifiers; software resolves GPIO mapping at runtime.

| Module signal | Physical PIN | Quecduino header | Notes |
| --- | --- | --- | --- |
| KY-021 S / digital output | 22 | D3 | Pull-up input; HIGH means door open |
| KY-032 OUT | 23 | D4 | Pull-up input; LOW means approach |
| Buzzer S / control | 67 | D9 | LOW on, HIGH silent |
| Module VCC | Suitable supply | Power header | Verify module rating |
| Module GND | GND | GND | Common ground required |

## Quick Start

### 1. Development Environment

Install UniRTOS CLI, its toolchain, and the appropriate USB driver for the EG800ZCN_LA board.
Follow the official [Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/security
```

### 3. Project Structure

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

### 4. Build the Project

Run in PowerShell from this demo directory:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
[SEC] Started door_open_high=1 IR_active_high=0 buzzer_active_high=0
[SEC] Single=250ms ON/OFF, both=100ms ON/OFF; input failures alarm slowly
[SEC] DoorValid=1 DoorRaw=1 DoorOpen=1 IRValid=1 IRRaw=0 Approach=1 Mode=BOTH_FAST Beep=1 BuzzerReady=1
```

## Code Overview

### Workflow

```text
security_demo_init() creates the task
  -> setup_hardware(): select 3.3V, map PINs, pull inputs up, buzzer off
  -> Read inputs every 20ms -> independently accumulate 60ms stable time
  -> security_alarm_update(): select mode and advance buzzer phase
  -> Write buzzer -> sleep -> repeat; mode changes restart the ON phase
```

| Door open / condition | Approach | Log mode | Buzzer / behavior |
| --- | --- | --- | --- |
| No | No | CLEAR | Off |
| Yes | No | DOOR | 250ms on / 250ms off |
| No | Yes | APPROACH | 250ms on / 250ms off |
| Yes | Yes | BOTH_FAST | 100ms on / 100ms off |
| Initial normal inputs not yet qualified | No explicit fault | CLEAR | Silent; qualified states join decisions |
| Input initialization/read failure | Any | FAULT | Slow beeps; exit after both inputs pass debounce again |
| Global 3.3V setup failure | Any | Task exits | Monitoring stops |
| Individual PIN initialization failure | Any | Error logged | Other channels continue; no automatic reinitialization |
| Buzzer unavailable / write failure | Any | Error logged | May be silent; failed writes are retried later |
| Disconnected input still readable | Depends on pull-up | Uses read levels | Door may appear open; IR may appear clear |

### Main APIs

| API | Purpose |
| --- | --- |
| `security_alarm_reset()` | Reset qualification and silence the alarm |
| `security_alarm_update()` | Qualify inputs, choose mode, and advance buzzer phases |
| `qosa_get_pin_default_cfg()` | Resolve physical PIN configuration |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | Read inputs / drive the buzzer |
| `qosa_task_create()` / `qosa_task_sleep_ms()` | Create the task / sleep between polls |

## Configuration

Parameters are in [main/inc/security_config.h](main/inc/security_config.h).

| Macro | Default | Meaning |
| --- | --- | --- |
| `SECURITY_DOOR_PIN` / `SECURITY_IR_PIN` / `SECURITY_BUZZER_PIN` | 22 / 23 / 67 | Physical PIN identifiers |
| `SECURITY_DOOR_OPEN_HIGH` | 1 | HIGH means open |
| `SECURITY_IR_ACTIVE_HIGH` | 0 | LOW means obstacle |
| `SECURITY_BUZZER_ACTIVE_HIGH` | 0 | Active-LOW buzzer |
| `SECURITY_POLL_MS` / `SECURITY_DEBOUNCE_MS` | 20 / 60 | Poll / independent debounce, accumulated sample ms |
| `SECURITY_SINGLE_HALF_MS` / `SECURITY_BOTH_HALF_MS` | 250 / 100 | Single or fault / both ON-OFF half-period, ms |
| `SECURITY_LOG_MS` | 1000 | Periodic log interval, ms |

## Community

[Visit the forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, and clean.
- Use clear commit messages describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and improvements through Issues or Pull Requests.