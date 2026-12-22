# Interactive Touch Counter Demo

## Overview

This example combines a KY-036 touch sensor, a one-digit JY005 display, an active buzzer and an RGB LED.
The directory remains interactive_timer, but the current application is a counter, not a countdown timer.
The total is stored in RAM and resets on reboot; the display shows only its units digit.

- Release stably, then touch stably to increment once; holding does not repeat.
- Each count starts a 100ms beep and advances green, red, blue, yellow, cyan and purple; the initial color is green.
- The digit cycles from 0 to 9; the 32-bit total saturates at `UINT32_MAX` instead of wrapping.
- Default startup feedback lights red, green and blue for 300ms each, then beeps for 100ms without touch input.
- Counting begins from zero afterward; set `COUNTER_STARTUP_SELF_TEST=0` to disable this self-test.

## Modules

| Module | Purpose | Current default |
| --- | --- | --- |
| KY-036 | Digital touch input | Active LOW DO, pull-up; AO unused |
| JY005 | One digit plus decimal point | Common anode, active LOW; DP always off |
| Active buzzer | Count feedback | LOW sounds, HIGH silences |
| RGB LED | Color feedback | Active HIGH, suitable for direct common-cathode drive |

JY005 here means the one-digit, eight-GPIO display, not a TM1637/MAX7219 module.
An active buzzer accepts a DC control level; passive-buzzer PWM tone generation is not provided. Verify polarity on the actual module.

## Wiring

Disconnect power before wiring and connect all grounds. These are SDK physical PINs, not GPIO indices; confirm D labels against your board revision.

| Module signal | SDK PIN | Board label |
| --- | --- | --- |
| KY-036 DO | 22 | D3 |
| Active buzzer S | 67 | D9 |
| RGB R | 49 | D13 / CLK |
| RGB G | 62 | D12 / MISO |
| RGB B | 64 | D10 / CS |
| JY005 a | 19 | D0 |
| JY005 b | 20 | D1 |
| JY005 c | 21 | D2 |
| JY005 d | 23 | D4 |
| JY005 e | 25 | D5 |
| JY005 f | 28 | D6 |
| JY005 g | 29 | D7 |
| JY005 DP | 66 | D8 |

GPIO voltage is configured to 3.3V; level-shift 5V inputs and use suitable drivers for the buzzer and loads exceeding GPIO current ratings.
Default display COM connects to a compatible 3.3V supply; use one resistor per segment (including DP) and connect by a through g and DP labels.
For common-cathode displays, connect COM to GND and set `COUNTER_SEG_ACTIVE_HIGH=1`. Default RGB COM connects to GND with one resistor per color; common-anode devices need active LOW configuration and a compatible supply.

## Quick Start

### 1. Development Environment

Refer to the [UNIRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare UniRTOS CLI, the SDK, board, flashing and logging environment.
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/interactive_timer
```

### 3. Project Structure

```text
interactive_timer/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/interactive_counter_config.h
|   |-- inc/interactive_counter.h
|   |-- src/interactive_counter.c
|   `-- src/main.c
|-- tests/
|-- README.md
`-- README_EN.md
```

### 4. Build the Project

Run in PowerShell from this demo directory:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
[COUNT] SELFTEST begin: R, G, B then buzzer; no touch required
[COUNT] SELFTEST done; release touch before counting
[COUNT] Total=0 Digit=0 Raw=1 Touch=0 Armed=1 Beep=0ms Color=0 Event=0
[COUNT] Total=1 Digit=1 Raw=0 Touch=1 Armed=0 Beep=100ms Color=1 Event=1
```

## Code Overview

### Workflow

```text
interactive_counter_init() runs through automatic registration
	-> Create a normal-priority task with a 3072-byte stack
	-> prepare_hardware(): select 3.3V, check pin conflicts and initialize GPIO
	-> feedback_self_test(): exercise available outputs, then reset the controller
	-> Read touch -> update debounce, count and beep -> refresh outputs and logs
	-> Sleep 20ms -> repeat; timing uses accumulated samples
```

| Condition | Count / output behavior |
| --- | --- |
| Release and touch each stable for 60ms | Increment, display units digit, beep 100ms and advance color |
| Held touch | No repeated counts; total saturates at `UINT32_MAX` |
| Touch read failure | Preserve total and digit, silence buzzer, turn RGB off; release and touch again after recovery |
| Touch initialization failure | No counting; available outputs still run self-test; fix and reboot |
| One output fails initialization | Log error, keep healthy channels running; no automatic reinitialization |
| Runtime output write failure | Log error and retry on later refreshes; hardware may not execute the request |
| Voltage setup failure or pin conflict | Hardware preparation fails; fix and reboot |

### Main APIs

| Function or macro | Purpose |
| --- | --- |
| `interactive_counter_reset()` | Reset total, digit, color and input qualification |
| `interactive_counter_input_fault()` | Preserve count, remove input qualification and cancel the beep |
| `interactive_counter_update()` | Qualify both touch and release after 60ms of stable samples |
| `interactive_counter_segments()` | Return standard glyphs for 0 through 9, or blank for an invalid digit |
| `qosa_get_pin_default_cfg()` / `qosa_pin_set_func()` | Resolve GPIO mapping and select mux |
| `qosa_gpio_init()` / `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | Initialize, read and write GPIO |
| `UNIRTOS_APP_EXPORT` | Register interactive_counter at priority 700 |

## Configuration

All macros below are in [main/inc/interactive_counter_config.h](main/inc/interactive_counter_config.h).

| Setting | Current value | Meaning |
| --- | --- | --- |
| `COUNTER_TOUCH_PIN` / `COUNTER_TOUCH_ACTIVE_HIGH` | 22 / 0 | Active LOW touch |
| `COUNTER_TOUCH_PULL` | `QOSA_GPIO_PULL_UP` | Pull-up, independent of active polarity |
| `COUNTER_BUZZER_PIN` / `COUNTER_BUZZER_ACTIVE_HIGH` | 67 / 0 | Active LOW sound |
| `COUNTER_BUZZER_ENABLED` | 1 | Set 0 to disable beep feedback and buzzer self-test |
| `COUNTER_RGB_RED_PIN` / `COUNTER_RGB_GREEN_PIN` / `COUNTER_RGB_BLUE_PIN` | 49 / 62 / 64 | RGB outputs |
| `COUNTER_RGB_ACTIVE_HIGH` / `COUNTER_SEG_ACTIVE_HIGH` | 1 / 0 | Active HIGH RGB, active LOW segments |
| `COUNTER_STARTUP_SELF_TEST` / `COUNTER_SELF_TEST_MS` | 1 / 300 | Startup test and duration per color |
| `COUNTER_POLL_MS` / `COUNTER_DEBOUNCE_MS` | 20 / 60 | Poll and bidirectional debounce times |
| `COUNTER_BEEP_MS` / `COUNTER_LOG_MS` | 100 / 1000 | Count beep and periodic log times |

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, clean.
- Use clear commit messages describing the purpose, scope and validation results of your changes.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through an Issue or Pull Request.