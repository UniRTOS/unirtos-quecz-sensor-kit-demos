# Water Level and Tilt Indication Demo

## Overview

This UniRTOS example combines an analog water-level sensor, KY-020 tilt switch, and active buzzer.
High water alone is logged; high water plus tilt produces fast beeps, and input faults produce slow beeps.
No additional LED is required. There is no pump, valve, relay, or power-disconnect output.

## Modules

| Module | Function | Constraint |
| --- | --- | --- |
| Analog water sensor | S/AO voltage through ADC1 | Assumes voltage rises with water level |
| KY-020 | Tilt detection | Internal pull-up, active LOW by default |
| Active buzzer module | Risk and fault indication | Active LOW, suitable driver required |
| EG800ZCN_LA board | Polling, classification, logs | No automatic shutoff output |

Water classification uses voltage hysteresis, not calibrated depth measurement.
Tilt requires stable samples; alarms clear automatically without a latch or manual reset.

## Wiring

Disconnect power before wiring and share ground. PIN numbers are SDK physical pins, not GPIO indices.

| Module | Signal | Board connector / SDK pin |
| --- | --- | --- |
| Analog water sensor | S / AO | A1 / ADC1 |
| KY-020 | S / digital output | D3 / PIN22, internal pull-up |
| Active buzzer | S / control | D9 / PIN67, LOW = sound |
| All modules | GND | Board GND |
| All modules | Power | Per specifications; prefer 3.3 V-compatible sensors |

Signals must be 3.3 V-compatible; never connect 5 V directly. Use a driven active buzzer; passive buzzers are unsupported.
Expose only the intended probe area to water and keep connectors/electronics dry.

## Quick Start

### 1. Development Environment

Follow the [UniRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare the UniRTOS CLI, SDK, board, flashing tools, and logging connection.
[env_config.json](env_config.json) selects `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/water_protect
```

### 3. Project Structure

```text
water_protect/
|-- CMakeLists.txt
|-- env_config.json
|-- main/
|   |-- inc/water_config.h
|   |-- inc/water_protect.h
|   |-- inc/include.h
|   |-- src/main.c
|   `-- src/water_protect.c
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
[WATER] tilt_active_high=0 buzzer_active_high=0; high-only=log, high+tilt=fast beep, fault=slow beep
[WATER] ADCValid=1 mV=1800 High=1 TiltValid=1 TiltRaw=1 Tilted=0 Mode=HIGH_WATER Beep=0 WriteOK=1
[WATER] ADCValid=1 mV=1800 High=1 TiltValid=1 TiltRaw=0 Tilted=1 Mode=SPILL_RISK Beep=1 WriteOK=1
[WATER] Buzzer unavailable; alarm delivery is not guaranteed
```

## Code Overview

### Workflow

```text
water_protect_init() -> create water_task()
  -> setup_gpio(): set voltage, initialize buzzer OFF before tilt input
  -> water_protect_reset(): initial FAULT, water not high
  -> ADC setup/read + tilt read -> water_protect_update()
  -> Write buzzer, log diagnostics, wait 20 ms -> repeat
```

| Water high | Qualified tilt | Mode | Buzzer |
| --- | --- | --- | --- |
| No | No | NORMAL | Off |
| No | Yes | NORMAL | Off |
| Yes | No | HIGH_WATER | Off; serial notice only |
| Yes | Yes | SPILL_RISK | 100 ms on / 100 ms off |
| ADC invalid or tilt unqualified/invalid | Either | FAULT | 500 ms on / 500 ms off |

Tilt candidates need 60 ms of accumulated stable samples, including startup and recovery after failed reads; FAULT slow beeps apply until qualified.
A qualified tilt value is retained until a changed candidate qualifies; a failed read invalidates qualification immediately.
Returning upright downgrades SPILL_RISK to HIGH_WATER; reaching the water clear threshold returns to NORMAL.

### Main APIs

| Function / macro | Responsibility |
| --- | --- |
| `water_protect_init()` | Prevent duplicate creation; start stack-4096 normal-priority task |
| `setup_gpio()` | Voltage, PIN mapping, conflicts, direction, pulls, initial output |
| `water_task()` | Retry failed ADC setup each poll, sample inputs, call logic, write buzzer, log |
| `water_protect_reset()` | Clear state and set initial FAULT; water starts not-high |
| `water_protect_update()` | Input faults take priority as FAULT; retain internal water hysteresis but not stale tilt; calculate mode and pulses |
| `qosa_adc_ioctl()` / `qosa_adc_get_volt()` | Set ADC scale and read millivolts |
| `UNIRTOS_APP_EXPORT` | Register `water_protect_init()` at priority 700 |

## Configuration

Settings are in [main/inc/water_config.h](main/inc/water_config.h).

| Parameter | Default | Meaning |
| --- | --- | --- |
| `WATER_ADC_CHANNEL` / `WATER_ADC_SCALE` | ADC1 / `QOSA_ADC_SCALE_LEVEL_2` | Readings are already millivolts, not water depth |
| `WATER_HIGH_MV` / `WATER_CLEAR_MV` | 1800 / 1500 mV | Valid sample >=1800 asserts, <=1500 clears; hold for 1500 < mV < 1800 |
| `WATER_MAX_MV` | 3300 | Software validity range 0..3300 mV |
| `WATER_TILT_PIN` / `WATER_TILT_ACTIVE_HIGH` | 22 / 0 | LOW means tilted; confirm polarity for the actual mounting orientation |
| `WATER_TILT_PULL` | `QOSA_GPIO_PULL_UP` | Internal pull-up on tilt input |
| `WATER_BUZZER_PIN` / `WATER_BUZZER_ACTIVE_HIGH` | 67 / 0 | LOW means sound |
| `WATER_POLL_MS` / `WATER_TILT_DEBOUNCE_MS` | 20 / 60 | Polling and accumulated stable-sample time in ms; actual periods also include ADC/scheduling overhead |
| `WATER_ALARM_HALF_MS` / `WATER_FAULT_HALF_MS` | 100 / 500 | Risk/fault beep half-period in ms |
| `WATER_LOG_MS` | 1000 | Nominal log interval in ms |

Calibrate thresholds against actual water-level voltages; reversed voltage response requires changing comparisons, not just threshold values.

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please submit changes as follows:

- Perform basic validation before submitting: env-setup, build, clean.
- Use a clear commit message describing the purpose, scope, and validation results.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through Issues or Pull Requests.