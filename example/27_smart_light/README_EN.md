# Smart Touch Night Light Demo

## Overview

This example combines a KY-018 photoresistor, a KY-036 touch sensor and an LED for touch toggling in darkness.
The current mode is `TOGGLE`, not hold-to-run, and there is no automatic turn-off timeout.

- In darkness, release stably and then touch stably to toggle the LED ON or OFF.
- Holding toggles only once; release stably again before the next toggle.
- Brightness requests OFF on the next sample and ignores touch; no PWM dimming is used.
- Holding touch while moving from bright to dark does not turn the LED on; release first to qualify.
- Startup, sensor faults and bright conditions disarm touch; LED startup self-test is disabled by default.

## Modules

| Module | Purpose | Current default |
| --- | --- | --- |
| KY-018 | Ambient light analog input | ADC1 in mV; assumes covering lowers voltage |
| KY-036 | Digital touch | Active LOW DO, pull-up; AO unused |
| LED | Night light output | Active HIGH PIN49, initialized OFF |

Light thresholds are voltages, not lux; calibrate 1500/1800mV for the actual module and confirm touch polarity.

## Wiring

Disconnect power before wiring and connect all module grounds to the board ground.

| Module | Signal | Board connection |
| --- | --- | --- |
| KY-018 | S / analog output | A1 / ADC1 |
| KY-018 | + / VCC | 3.3V |
| KY-018 | - / GND | GND |
| KY-036 | DO | PIN22 / D3 |
| KY-036 | + / VCC | 3.3V |
| KY-036 | G / GND | GND |
| KY-036 | AO | Not connected |
| Bare LED | Anode, through resistor | PIN49 / D13 (CLK) |
| Bare LED | Cathode | GND |

PIN22 and PIN49 are SDK physical PINs, not GPIO indices; confirm D labels against your board revision. A1 is the ADC1 analog connector.
GPIO voltage is configured to 3.3V and ADC uses `QOSA_ADC_SCALE_LEVEL_2`; check board input limits and level-shift 5V inputs.
A bare LED needs current limiting; use external drivers for loads exceeding GPIO current ratings. Wire separately powered LED modules to their specifications and keep lamp light off the photoresistor.

## Quick Start

### 1. Development Environment

Refer to the [UNIRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare UniRTOS CLI, the SDK, board, flashing and logging environment.
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/smart_light
```

### 3. Project Structure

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

### 4. Build the Project

Run in PowerShell from this demo directory:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
[NIGHT] dark=1500mV bright=1800mV dark_voltage_high=0 mode=TOGGLE debounce=100ms
[NIGHT] Light=1100mV Env=DARK TouchRaw=1 Touch=0 LED=OFF Armed=1 Mode=TOGGLE
[NIGHT] Light=1100mV Env=DARK TouchRaw=0 Touch=1 LED=ON Armed=0 Mode=TOGGLE
[NIGHT] Light=2497mV Env=BRIGHT TouchRaw=0 Touch=1 LED=OFF Armed=0 Mode=TOGGLE
```

## Code Overview

### Workflow

```text
night_light_init() runs through automatic registration
	-> Set GPIO to 3.3V, initialize LED OFF, touch input and ADC scale
	-> Create a normal-priority task with a 2048-byte stack and reset controller
	-> Optional led_self_test(): three 500ms ON / 500ms OFF pulses, disabled by default
	-> Read ADC and touch -> update hysteresis, debounce and qualification -> write LED and log
	-> Sleep 50ms -> repeat; timing uses accumulated samples
```

| Condition (default dark-low) | State / output request |
| --- | --- |
| Voltage <= 1500mV | Enter darkness and allow touch qualification |
| 1500mV < voltage < 1800mV | Retain previous environment state, not necessarily LED state |
| Voltage >= 1800mV | Enter bright state, turn LED off and disarm touch |
| Release and touch each stable for >=100ms in darkness | Toggle LED once; holding does not repeat |
| Startup, reset or fault recovery | Default to bright and OFF; darkness and release must qualify again |
| ADC/GPIO read failure or voltage <0 / >3300mV | Reset state, request OFF and retry reads next iteration; 0 and 3300mV pass the range check |
| LED write failure | Log and retry current request next iteration, without lockout or reset; hardware may not execute it |
| Voltage, GPIO or ADC-scale initialization failure | Do not create task; fix and reboot, no automatic reinitialization |

### Main APIs

| Function or macro | Purpose |
| --- | --- |
| `night_light_reset()` | Reset to bright environment, LED OFF and unarmed touch |
| `night_light_touch_active()` | Convert raw level using independently configured active polarity |
| `night_light_update()` | Voltage hysteresis, bidirectional debounce and dark-environment touch toggle |
| `configure_gpio()` | Query mapping, select mux and initialize GPIO |
| `qosa_adc_ioctl()` / `qosa_adc_get_volt()` | Set ADC scale and read millivolts |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | Read touch and write LED |
| `UNIRTOS_APP_EXPORT` | Register smart_night_light at priority 700 |

## Configuration

All settings are in [main/inc/night_light_config.h](main/inc/night_light_config.h).

| Setting | Current value | Meaning |
| --- | --- | --- |
| `NIGHT_LIGHT_ADC_CHANNEL` / `NIGHT_LIGHT_ADC_SCALE` | `QOSA_ADC1_CHANNEL` / `QOSA_ADC_SCALE_LEVEL_2` | A1 analog input |
| `NIGHT_LIGHT_TOUCH_PIN` / `NIGHT_LIGHT_LED_PIN` | 22 / 49 | Physical input and output PINs |
| `NIGHT_LIGHT_TOUCH_ACTIVE_HIGH` / `NIGHT_LIGHT_TOUCH_PULL` | 0 / `QOSA_GPIO_PULL_UP` | Active LOW touch; pull configured independently |
| `NIGHT_LIGHT_LED_ACTIVE_HIGH` / `NIGHT_LIGHT_LED_SELF_TEST` | 1 / 0 | Active HIGH LED, self-test disabled |
| `NIGHT_LIGHT_DARK_VOLTAGE_HIGH` | 0 | Assumes covering lowers voltage |
| `NIGHT_LIGHT_DARK_THRESHOLD_MV` / `NIGHT_LIGHT_BRIGHT_THRESHOLD_MV` | 1500 / 1800 | Dark/bright thresholds in mV |
| `NIGHT_LIGHT_POLL_MS` / `NIGHT_LIGHT_DEBOUNCE_MS` | 50 / 100 | Poll sleep and debounce accumulation |
| `NIGHT_LIGHT_LOG_INTERVAL_MS` / `NIGHT_LIGHT_TOUCH_DIAGNOSTIC_MS` | 1000 / 15000 | Periodic log and no-edge diagnostic intervals |

Choose thresholds from covered and illuminated readings. By default, dark threshold must be below bright threshold; if covering raises voltage, set `NIGHT_LIGHT_DARK_VOLTAGE_HIGH=1` and make dark threshold greater than bright threshold.
In dark-high mode, voltage >= dark threshold selects dark, <= bright threshold selects bright, and the interval retains environment state. The header rejects invalid threshold ordering.
Set touch/LED polarities and input pull for the actual modules. `NIGHT_LIGHT_LED_SELF_TEST=1` forces blinking even in bright conditions; keep 0 for normal operation.

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, clean.
- Use clear commit messages describing the purpose, scope and validation results of your changes.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through an Issue or Pull Request.