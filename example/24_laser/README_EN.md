# Laser Touch Control Demo

## Overview

This example uses KY-036 touch input to control a KY-008 module or compatible driver enable.
**Current mode is TOUCH ONLY: obstacle protection is disabled.** KY-032 is diagnostic only and does not decide the output.
Obstacles, IR chatter, KY-032 read failures and KY-032 initialization failures neither inhibit nor turn off the output.

- Software requests OFF by default; there is no startup blink or automatic emission self-test.
- After boot, release stably for 60ms, then hold touch for 60ms before ON is requested.
- Hold to run, not touch to toggle. Release requests OFF on the next sample without OFF debounce.
- A touch read failure clears qualification and requests OFF; recovery requires release and a new touch.
- An output write failure latches lockout until reboot and retries OFF; actual output may be unknown, so disconnect laser power.

## Modules

| Module | Purpose | Current default |
| --- | --- | --- |
| KY-036 | Hold-to-run touch input | Active HIGH DO, pull-down; verify physical polarity |
| KY-008 or compatible driver | Controlled load | PIN49 HIGH=ON, LOW=OFF |
| KY-032 | IR diagnostics | Active LOW OUT, pull-up; no protection function |

## Wiring

Disconnect power before wiring and connect all grounds. These are SDK physical PINs, not GPIO indices; confirm D labels against your board revision.

| Module signal | SDK PIN | Quecduino header | Current polarity / pull |
| --- | --- | --- | --- |
| KY-036 DO, not AO | 22 | D3 | HIGH=touched, internal pull-down |
| KY-032 OUT, not EN | 23 | D4 | LOW=blocked, internal pull-up, diagnostic only |
| KY-008 control / driver enable | 49 | D13 | HIGH=ON, LOW=OFF |

GPIO voltage is configured to 3.3V; level-shift 5V inputs, confirm the S pin function, and use a suitable constant-current driver with external default-OFF bias. Do not power a bare laser diode from GPIO.
Disconnect the laser load and validate with a resistor-limited LED first. Enclose the beam path; never aim at eyes or reflective surfaces.
This software is not a safety interlock and guarantees neither maximum shutdown latency nor OFF during power transitions. Retain manual power disconnection; software OFF is not power isolation.

## Quick Start

### 1. Development Environment

Refer to the [UNIRTOS Quick Start](https://docs.quectel.com/zh/UniRTOS/UniRTOS%E6%96%87%E6%A1%A3/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B/%E5%BF%AB%E9%80%9F%E4%B8%8A%E6%89%8B.html).
Prepare UniRTOS CLI, the SDK, board, flashing and logging environment.
[env_config.json](env_config.json) selects module `EG800ZCN_LA` and SDK `1.0.6`.

### 2. Get the Code

```powershell
unirtos-cli new -r unirtos-quecduino-sensor-kit-demos
cd unirtos-quecduino-sensor-kit-demos-1.0.0/fusion_example/laser
```

### 3. Project Structure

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

### 4. Build the Project

Run in PowerShell from this demo directory:

```powershell
unirtos-cli env-setup
unirtos-cli build -m EG800ZCN_LA -v EG800ZCNLAR01A01_OCPU_20260626
```

### 5. Example Logs

```text
[LASER] TOUCH ONLY, obstacle protection DISABLED: touch_active_high=1 output_active_high=1
[LASER] Release first; OFF has no debounce; poll=10ms, not a safety-rated interlock
[LASER] Armed: release qualified; waiting for held touch on PIN22
[LASER] TouchValid=1 TouchRaw=1 Touched=1 IRValid=1 IRRaw=0 Blocked=1 Armed=1 RequestOn=1 WriteOK=1 Lockout=0
[LASER] Reason=ON ClearMs=60 ReleaseMs=0 TouchMs=60 TouchEdges=1 IREdges=0
```

## Code Overview

### Workflow

```text
laser_demo_init() runs through automatic registration
	-> Set voltage and create a normal-priority task with a 4096-byte stack
	-> setup_hardware(): initialize output OFF, then touch and IR diagnostics
	-> Read touch -> accumulate release/touch qualification -> write output and log
	-> Sleep 10ms -> repeat; qualification uses accumulated samples
KY-032 is diagnostic only and never decides ON or OFF
```

| Condition | State / output request |
| --- | --- |
| Startup or recovery from a touch fault | Stable release for 60ms, then stable touch for 60ms before ON |
| Qualified and held touch | Remain ON; this is not touch-to-toggle |
| Release or touch read failure | Request OFF in that iteration, without OFF debounce; read failure clears qualification |
| KY-032 obstacle, chatter, read or initialization failure | Diagnostics only; neither inhibit nor switch OFF |
| Output write failure | Lockout until reboot, retry OFF each iteration; disconnect laser power if actual output is unknown |
| Output or touch initialization failure | Attempt OFF and exit task |
| Voltage, output/touch mapping or related initialization failure | Block operation; fix and reboot |

### Main APIs

| Function or macro | Purpose |
| --- | --- |
| `laser_interlock_reset()` | Clear ON request, qualification and accumulated times |
| `laser_interlock_update()` | Hold-to-run state machine; obstacle argument currently unused |
| `setup_hardware()` | Voltage, mapping/conflict checks, OFF output and input setup |
| `write_laser()` | Write enable; on failure latch lockout and immediately attempt OFF again |
| `qosa_gpio_get_level()` / `qosa_gpio_set_level()` | Sample inputs and write output |
| `UNIRTOS_APP_EXPORT` | Register laser_interlock at priority 700 |

## Configuration

Settings are in [main/inc/laser_config.h](main/inc/laser_config.h).

| Setting | Current value | Meaning |
| --- | --- | --- |
| `LASER_TOUCH_PIN` / `LASER_OBSTACLE_PIN` / `LASER_OUTPUT_PIN` | 22 / 23 / 49 | Touch, diagnostics and output |
| `LASER_TOUCH_ACTIVE_HIGH` | 1 | Provisional HIGH=touched; build definition can override |
| `LASER_TOUCH_PULL` | `QOSA_GPIO_PULL_DOWN` | Provisional pull-down; independently overridable |
| `LASER_ACTIVE_HIGH` | 1 | HIGH=ON, LOW=OFF |
| `LASER_POLL_MS` / `LASER_QUALIFY_MS` | 10 / 60 | Poll sleep and qualification threshold |
| `LASER_LOG_MS` | 1000 | Accumulated periodic log interval; important state changes also log |

Confirm touch polarity on the actual module: measure released and touched levels with laser power disconnected. If active LOW, set polarity to 0 and choose a suitable pull-up/default-inactive bias.

## Community

[Quectel Chinese Forum](https://forumschinese.quectel.com/c/66-category/66)

## Contributing

Contributions are welcome. Please follow these guidelines:

- Run basic validation before submitting: env-setup, build, clean.
- Use clear commit messages describing the purpose, scope and validation results of your changes.
- Update the README and related documentation when adding features or changing behavior.
- Submit bug fixes and feature improvements through an Issue or Pull Request.