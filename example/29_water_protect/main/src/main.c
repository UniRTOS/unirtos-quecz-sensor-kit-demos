#include "water_config.h"
#include "water_protect.h"
#include "qosa_adc.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

static qosa_task_t water_task_handle = QOSA_NULL;
static qosa_pin_cfg_t pin_config[2];
static int pin_ready[2];
static const qosa_uint8_t physical_pins[2] = {WATER_BUZZER_PIN, WATER_TILT_PIN};

static qosa_gpio_level_e buzzer_level(int on)
{
    return ((on != 0) == (WATER_BUZZER_ACTIVE_HIGH != 0)) ?
           QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int setup_gpio(void)
{
    unsigned int index;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[WATER] GPIO voltage setup failed; buzzer unavailable");
        return 0;
    }
    for (index = 0U; index < 2U; ++index)
    {
        pin_ready[index] = 0;
        if (qosa_get_pin_default_cfg(physical_pins[index], &pin_config[index]) != QOSA_GPIO_SUCCESS ||
            pin_config[index].gpio_num >= QOSA_GPIO_MAX)
        {
            QLOGE("[WATER] PIN%u mapping failed", (unsigned int)physical_pins[index]);
            continue;
        }
        if ((index == 1U && (physical_pins[0] == physical_pins[1] ||
             (pin_ready[0] && pin_config[0].gpio_num == pin_config[1].gpio_num))) ||
            qosa_pin_set_func(physical_pins[index], pin_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(pin_config[index].gpio_num,
                          index == 0U ? QOSA_GPIO_DIRECTION_OUTPUT : QOSA_GPIO_DIRECTION_INPUT,
                          index == 0U ? QOSA_GPIO_PULL_NONE : WATER_TILT_PULL,
                          index == 0U ? buzzer_level(0) : QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[WATER] PIN%u init/conflict failed", (unsigned int)physical_pins[index]);
            continue;
        }
        pin_ready[index] = 1;
        QLOGI("[WATER] PIN%u -> GPIO%d ready", (unsigned int)physical_pins[index],
              (int)pin_config[index].gpio_num);
    }
    return 1;
}

static void water_task(void *context)
{
    static const char *names[] = {"NORMAL", "HIGH_WATER", "SPILL_RISK", "FAULT"};
    water_protect_t state;
    qosa_adc_aux_scale_e scale = WATER_ADC_SCALE;
    int adc_ready = 0;
    int last_mode = -1;
    int last_adc_valid = -1;
    int last_tilt_valid = -1;
    int last_write_ok = -1;
    unsigned int log_elapsed = WATER_LOG_MS;
    (void)context;
    if (!setup_gpio())
    {
        return;
    }
    water_protect_reset(&state);
    QLOGI("[WATER] ADC=%d high=%dmV clear=%dmV; calibrate thresholds before use",
          WATER_ADC_CHANNEL, WATER_HIGH_MV, WATER_CLEAR_MV);
    QLOGI("[WATER] tilt_active_high=%d buzzer_active_high=%d; high-only=log, high+tilt=fast beep, fault=slow beep",
          WATER_TILT_ACTIVE_HIGH, WATER_BUZZER_ACTIVE_HIGH);
    for (;;)
    {
        int millivolts = -1;
        int adc_valid;
        int tilt_valid;
        int tilted;
        int write_ok;
        qosa_gpio_level_e tilt_raw = QOSA_GPIO_LEVEL_HIGH;
        if (!adc_ready)
        {
            adc_ready = qosa_adc_ioctl(WATER_ADC_CHANNEL, QOSA_ADC_IOCTL_SET_SCALE, &scale) == QOSA_ADC_SUCCESS;
        }
        adc_valid = adc_ready && qosa_adc_get_volt(WATER_ADC_CHANNEL, &millivolts) == QOSA_ADC_SUCCESS &&
                    millivolts >= 0 && millivolts <= WATER_MAX_MV;
        tilt_valid = pin_ready[1] &&
                     qosa_gpio_get_level(pin_config[1].gpio_num, &tilt_raw) == QOSA_GPIO_SUCCESS;
        tilted = (tilt_raw == QOSA_GPIO_LEVEL_HIGH) == (WATER_TILT_ACTIVE_HIGH != 0);
        water_protect_update(&state, adc_valid, millivolts, tilt_valid, tilted, WATER_POLL_MS);
        write_ok = pin_ready[0] &&
                   qosa_gpio_set_level(pin_config[0].gpio_num, buzzer_level(state.buzzer_on)) == QOSA_GPIO_SUCCESS;
        if (last_mode != (int)state.mode || last_adc_valid != adc_valid ||
            last_tilt_valid != tilt_valid || last_write_ok != write_ok || log_elapsed >= WATER_LOG_MS)
        {
            QLOGI("[WATER] ADCValid=%d mV=%d High=%d TiltValid=%d TiltRaw=%d Tilted=%d Mode=%s Beep=%d WriteOK=%d",
                  adc_valid, millivolts, adc_valid ? state.water_high : -1,
                  tilt_valid, (int)tilt_raw, state.tilt_valid ? state.tilted : -1,
                  names[state.mode], state.buzzer_on, write_ok);
            if (!write_ok)
            {
                QLOGE("[WATER] Buzzer unavailable; alarm delivery is not guaranteed");
            }
            last_mode = (int)state.mode;
            last_adc_valid = adc_valid;
            last_tilt_valid = tilt_valid;
            last_write_ok = write_ok;
            log_elapsed = 0U;
        }
        qosa_task_sleep_ms(WATER_POLL_MS);
        log_elapsed += WATER_POLL_MS;
    }
}

void water_protect_init(void)
{
    int result;
    if (water_task_handle != QOSA_NULL)
    {
        return;
    }
    result = qosa_task_create(&water_task_handle, 4096U, QOSA_PRIORITY_NORMAL,
                              "water_protect", water_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        water_task_handle = QOSA_NULL;
        QLOGE("[WATER] Task create failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "water_protect", water_protect_init);