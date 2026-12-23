# Infrared and Ultrasonic Avoidance Alarm Demo

## Overview

This example combines KY-032 infrared detection, HC-SR04 ranging, an active buzzer,
and an RGB LED to indicate obstacle states.
An alarm requires IR OUT LOW AND a valid current distance strictly below 200mm.
Exactly 200mm does not alarm. Startup output self-test and continuous diagnostic ranging are enabled by default.
There is no IR debounce or alarm latch, and old distances are never reused.

## Modules

| Module | Purpose | Default levels |
| --- | --- | --- |
| KY-032 | Reflective obstacle detection | Pull-up input, LOW means obstacle |
| HC-SR04 | Distance from echo pulse duration | TRIG pulse output, ECHO input |
| Active buzzer | Audible alarm | LOW on, HIGH silent |
| RGB LED | Green / blue / red / yellow indication | Each channel HIGH on |

KY-032 does not classify people or objects; adjust its EN/jumper, sensitivity, and placement.
Accepted HC-SR04 distances are 20–4000mm; there is a blind zone roughly below 2cm.

## Wiring

Wire with power off and common ground; signals must suit 3.3V GPIO, the active buzzer module must include a driver, and RGB channels need current limiting.
HC-SR04 5V ECHO must be level-converted into the allowed 3.3V GPIO range; never connect it directly.

| Signal | Physical PIN | Quecduino header |
| --- | --- | --- |
| KY-032 OUT | 23 | D4, not D3 |
| HC-SR04 TRIG | 19 | D0 |
| HC-SR04 ECHO through voltage conversion | 20 | D1 |
| Buzzer S | 67 | D9 |
| RGB R | 49 | D13 / CLK |
| RGB G | 62 | D12 / MISO |
| RGB B | 64 | D10 / CS |
| HC-SR04 VCC | Required 5V supply | Power header, never GPIO |
| Other module VCC | Compatible supply | Check module ratings |
| All GND | GND | Common ground |

## Quick Start

### 1. Development Environment

Install UniRTOS CLI, its toolchain, and USB drivers for the EG800ZCN_LA board.
Follow the official [Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/smart_avoidance
```

### 3. Project Structure

```text
smart_avoidance/
  CMakeLists.txt
  env_config.json
  main/inc/avoidance_config.h
  main/inc/avoidance.h
  main/inc/avoidance_ultrasonic.h
  main/src/main.c
  main/src/avoidance.c
  main/src/avoidance_ultrasonic.c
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
[AVOID] SELFTEST begin: R/G/B then buzzer, independent of sensors
[AVOID] SELFTEST done
[AVOID] Started: IR LOW active, threshold=200mm buzzer_active_high=0 RGB_active_high=1
[AVOID] Diagnostic measure_always=1; alarm still requires IR LOW AND near distance
[AVOID] IRValid=1 Raw=0 Obstacle=1 USReady=1 Measured=1 DistanceValid=1 Distance=150mm State=ALARM
[US] Result=NO_ECHO_RISE Echo=0 ClockStart=14 ClockLast=25014 Pulse=0us Expired=0
```

## Code Overview

### Workflow

```text
smart_avoidance_init() creates task -> setup_pins(): select 3.3V, map PINs, outputs off
  -> feedback_self_test(): request R/G/B/buzzer in sequence, 300ms each, without sensors
  -> Create ranging timer -> read IR -> measure each loop by default -> reread IR
  -> avoidance_decide(): combine inputs; default diagnostics override ranging failures as FAULT
  -> Update light/sound -> sleep 100ms -> repeat (distance reset to invalid)
ALARM toggles red/sound each loop, starting ON after state changes; phases include acquisition/scheduling
```

| Inputs / condition | Log state | Feedback / behavior |
| --- | --- | --- |
| IR HIGH, default diagnostic ranging succeeds | CLEAR | Green, silent |
| IR LOW, valid distance < 200mm | ALARM | Red and buzzer switch together |
| IR LOW, valid distance >= 200mm | FAR | Blue, silent; includes exactly 200mm |
| IR read failure, or IR LOW with invalid distance | FAULT | Yellow, silent; distance unknown |
| Default diagnostics: ultrasonic unavailable or ranging fails, including IR HIGH | FAULT | Yellow, silent; no stale distance reused |
| Continuous diagnostics disabled, IR HIGH | CLEAR | Green, silent; no measurement does not mean success |
| `NO_ECHO_RISE` / `ECHO_HIGH_BEFORE_TRIGGER` / `ECHO_HIGH_TIMEOUT` | Invalid range | Missing echo, HIGH before trigger, or HIGH timeout |
| `CLOCK_NOT_ADVANCING_OR_POLL_LIMIT` / `CLOCK_REVERSED_OR_ERROR` | Invalid range | Clock stalled, reversed, failed, or poll budget exhausted |
| `TIMER_START_ERROR` / `TIMER_STOP_ERROR` / `INVALID_ARGUMENT_OR_TIMER` | Invalid range | Timer/argument error, including stop cleanup failure |
| `ECHO_READ_ERROR` / `PULSE_OUT_OF_RANGE` | Invalid range | Read failure or pulse out of range |
| `TRIG_WRITE_OR_CLOCK_ERROR` / `TRIG_LOW_CLEANUP_ERROR` | Invalid range | TRIG/clock error or final LOW write failure |
| Global 3.3V setup failure | Task exits | Monitoring stops |
| Individual PIN initialization / output write failure | Error logged | Available channels continue; no reinitialization, failed writes retried later |

### Main APIs

| API | Purpose |
| --- | --- |
| `avoidance_decide()` | Combine IR and distance conditions |
| `avoidance_echo_mm()` | Validate echo and convert to distance |
| `avoidance_ultrasonic_init()` / `avoidance_ultrasonic_read()` | Create timer / acquire current distance |
| `avoidance_ultrasonic_status()` | Return the most recent ranging status string |
| `qosa_hw_timer_create()` / `qosa_hw_timer_start()` | Create / start hardware timer |
| `qosa_hw_timer_get_count()` / `qosa_hw_timer_stop()` | Read count / stop timer |

## Configuration

Parameters are in [main/inc/avoidance_config.h](main/inc/avoidance_config.h); fixed ranging values appear at the end of the table.

| Macro | Default | Meaning |
| --- | --- | --- |
| `AVOID_IR_PIN` / `AVOID_TRIG_PIN` / `AVOID_ECHO_PIN` | 23 / 19 / 20 | IR and ranging physical PINs |
| IR polarity (fixed in task) | LOW active | No separate polarity macro |
| `AVOID_BUZZER_PIN` | 67 | Buzzer physical PIN |
| `AVOID_RGB_RED_PIN` / `AVOID_RGB_GREEN_PIN` / `AVOID_RGB_BLUE_PIN` | 49 / 62 / 64 | RGB physical PINs |
| `AVOID_BUZZER_ACTIVE_HIGH` / `AVOID_RGB_ACTIVE_HIGH` | 0 / 1 | Buzzer LOW, LED HIGH active |
| `AVOID_STARTUP_SELF_TEST` / `AVOID_SELF_TEST_MS` | 1 / 300 | Enable self-test / per-channel ms |
| `AVOID_DIAGNOSTIC_MEASURE_ALWAYS` | 1 | Always measure and expose ranging faults |
| `AVOID_IR_STATIC_WARN_MS` | 15000 | Unchanged IR reminder in accumulated ms, not proof of failure |
| `AVOID_THRESHOLD_MM` | 200 | Strictly-less-than alarm threshold |
| `AVOID_POLL_MS` / `AVOID_LOG_MS` | 100 / 1000 | Poll sleep / accumulated log interval, ms |
| `AVOID_ECHO_TIMEOUT_US` / `AVOID_TIMER_PERIOD_US` | 25000 / 100000 | Edge timeout / timer period, µs |
| `AVOID_MAX_POLLS` | 200000 | Maximum polls per wait |
| TRIG LOW / HIGH (fixed) | >= 2 / >= 12 us | Require ECHO LOW, then trigger and wait for both edges |
| Valid pulse / distance (fixed) | 116–23200 us / 20–4000mm | Inclusive; distance = `(pulse_us * 10 + 29) / 58` |

## Community

[Visit the forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, and clean.
- Use clear commit messages describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and improvements through Issues or Pull Requests.