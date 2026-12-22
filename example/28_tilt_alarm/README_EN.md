# Tilt and Topple Alarm Demo

## Overview

This example combines a KY-020 tilt switch, KY-017 mercury switch, an active buzzer,
and an LED for graded attitude warnings.
The indication depends on mounting orientation and does not measure angles.
Both current debounced inputs must be active together for TOPPLED; historical triggers are not latched.
Restoring one downgrades to TILT; restoring both clears to NORMAL after debounce.
No reset button is required.

## Modules

| Module | Purpose | Default active level |
| --- | --- | --- |
| KY-020 | Digital tilt input | LOW, pull-up input |
| KY-017 | Digital mercury-switch input | HIGH, pull-up input |
| Active buzzer module | Topple/fault sound | LOW on, HIGH silent |
| LED module | Tilt, topple, and fault indication | HIGH on, LOW off |

Module variants and mounting orientation can change the observed trigger direction; calibrate each separately.
Keep the mercury switch intact and follow local handling and disposal requirements.

## Wiring

Wire with power off and common ground; signals must suit 3.3V GPIO, the active buzzer module must include a driver, and bare LEDs need series resistors.
Numbers below are SDK PIN identifiers; software resolves GPIO mapping at runtime.

| Device | Signal | Quecduino header | Physical PIN | Default |
| --- | --- | --- | --- | --- |
| KY-020 | S / digital output | D3 | 22 | LOW active, pull-up |
| KY-017 | S / digital output | D4 | 23 | HIGH active, pull-up |
| Active buzzer | S / control | D9 | 67 | LOW on |
| LED | S / control | D13 | 49 | HIGH on |
| All modules | VCC | Compatible supply | Never GPIO | Check voltage rating |
| All modules | GND | GND | GND | Common ground |

## Quick Start

### 1. Development Environment

Install UniRTOS CLI, its toolchain, and USB drivers for the EG800ZCN_LA board.
Follow the official [Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/tilt_alarm
```

### 3. Project Structure

```text
tilt_alarm/
  CMakeLists.txt
  env_config.json
  main/inc/tilt_config.h
  main/inc/tilt_alarm.h
  main/src/main.c
  main/src/tilt_alarm.c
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
[TILT] Started KY020_active_high=0 KY017_active_high=1 buzzer_active_high=0 LED_active_high=1
[TILT] KY020Valid=1 Raw=1 Active=0 KY017Valid=1 Raw=0 Active=0 Mode=NORMAL Beep=0 LED=0 BuzzerOK=1 LedOK=1
[TILT] KY020Valid=1 Raw=0 Active=1 KY017Valid=1 Raw=1 Active=1 Mode=TOPPLED Beep=1 LED=1 BuzzerOK=1 LedOK=1
[TILT] Output unavailable; requested indication is not guaranteed
```

## Code Overview

### Workflow

```text
tilt_demo_init() creates the task
  -> setup_hardware(): select 3.3V, map PINs, outputs off before input setup
  -> tilt_alarm_reset() starts in FAULT
  -> Read inputs every 20ms -> independently accumulate 60ms stable time
  -> tilt_alarm_update(): select mode and phase -> write outputs independently
  -> Sleep -> repeat; mode changes reset phase
```

| KY-020 active / condition | KY-017 active | Log mode | LED | Buzzer / behavior |
| --- | --- | --- | --- | --- |
| No | No | NORMAL | Off | Off |
| Yes | No | TILT | 500ms on / 500ms off | Off |
| No | Yes | TILT | 500ms on / 500ms off | Off |
| Yes | Yes | TOPPLED | Steady on | 100ms on / 100ms off |
| Either invalid or not initially qualified | Any | FAULT | 500ms on / 500ms off | Same slow phase; recovery requires debounce again |
| Global 3.3V setup failure | Any | Task exits | No further updates | Monitoring stops |
| Individual PIN initialization failure | Any | Error logged | Other channels continue | No automatic reinitialization |
| Either output write fails | Any | Error logged | Outputs retried independently | Other output still attempted; indication may be missing |
| Disconnected input still readable | Depends on pull-up | Uses read levels | Follows state | KY017 may appear active; KY020 may appear inactive |

### Main APIs

| API | Purpose |
| --- | --- |
| `tilt_alarm_reset()` | Reset state into initial FAULT |
| `tilt_alarm_update()` | Debounce inputs, select mode, and update phase |
| `qosa_get_pin_default_cfg()` | Resolve physical PIN configuration |
| `qosa_gpio_init()` / `qosa_gpio_get_level()` | Initialize GPIO / read switches |
| `qosa_gpio_set_level()` | Drive LED and buzzer |
| `qosa_task_create()` / `qosa_task_sleep_ms()` | Create task / sleep between polls |

## Configuration

Parameters are in [main/inc/tilt_config.h](main/inc/tilt_config.h).

| Macro | Default | Meaning |
| --- | --- | --- |
| `TILT_KY020_PIN` / `TILT_KY017_PIN` | 22 / 23 | Input physical PINs |
| `TILT_BUZZER_PIN` / `TILT_LED_PIN` | 67 / 49 | Output physical PINs |
| `TILT_KY020_ACTIVE_HIGH` / `TILT_KY017_ACTIVE_HIGH` | 0 / 1 | KY020 LOW, KY017 HIGH active |
| `TILT_KY020_PULL` / `TILT_KY017_PULL` | `QOSA_GPIO_PULL_UP` | Both inputs pulled up |
| `TILT_BUZZER_ACTIVE_HIGH` / `TILT_LED_ACTIVE_HIGH` | 0 / 1 | Buzzer LOW, LED HIGH active |
| `TILT_POLL_MS` / `TILT_DEBOUNCE_MS` | 20 / 60 | Poll / per-input debounce, accumulated sample ms |
| `TILT_WARNING_HALF_MS` | 500 | Single-input LED half-period, ms |
| `TILT_ALARM_HALF_MS` | 100 | Both-input buzzer half-period, ms |
| `TILT_FAULT_HALF_MS` | 500 | Fault LED/buzzer half-period, ms |
| `TILT_LOG_MS` | 1000 | Accumulated periodic log interval, ms |

## Community

[Visit the forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, and clean.
- Use clear commit messages describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and improvements through Issues or Pull Requests.