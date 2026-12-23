#include "night_light.h"
#include "night_light_config.h"
#include "qosa_adc.h"
#include "qosa_gpio.h"
#include "qosa_dev_eigen.h"
#include "qosa_pinctrl.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

static qosa_task_t night_light_task_handle = QOSA_NULL;
static qosa_pin_cfg_t touch_config;
static qosa_pin_cfg_t led_config;

static qosa_gpio_level_e led_level(int on)
{
    return (on == NIGHT_LIGHT_LED_ACTIVE_HIGH) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int configure_gpio(qosa_uint8_t pin, qosa_pin_cfg_t *config,
                           qosa_gpio_direction_e direction, qosa_gpio_pull_e pull,
                           qosa_gpio_level_e level)
{
    if (qosa_get_pin_default_cfg(pin, config) != QOSA_GPIO_SUCCESS ||
        config->gpio_num >= QOSA_GPIO_MAX ||
        qosa_pin_set_func(pin, config->gpio_func) != QOSA_PINCTRL_SUCCESS ||
        qosa_gpio_init(config->gpio_num, direction, pull, level) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[NIGHT] GPIO init failed: PIN%u", (unsigned int)pin);
        return 0;
    }
    QLOGI("[NIGHT] PIN%u -> GPIO%d", (unsigned int)pin, (int)config->gpio_num);
    return 1;
}

static int led_self_test(void)
{
#if NIGHT_LIGHT_LED_SELF_TEST
    unsigned int pulse;
    QLOGI("[NIGHT] LED SELF TEST: PIN%u GPIO%d, 3 pulses; independent of sensors",
          NIGHT_LIGHT_LED_PIN, (int)led_config.gpio_num);
    for (pulse = 0U; pulse < 3U; ++pulse)
    {
        int on_result = qosa_gpio_set_level(led_config.gpio_num, led_level(1));
        int off_result;
        QLOGI("[NIGHT] LED TEST %u ON: requested level=%d ret=%d",
              pulse + 1U, (int)led_level(1), on_result);
        qosa_task_sleep_ms(500U);
        off_result = qosa_gpio_set_level(led_config.gpio_num, led_level(0));
        QLOGI("[NIGHT] LED TEST %u OFF: requested level=%d ret=%d",
              pulse + 1U, (int)led_level(0), off_result);
        if (on_result != QOSA_GPIO_SUCCESS || off_result != QOSA_GPIO_SUCCESS)
        {
            return 0;
        }
        qosa_task_sleep_ms(500U);
    }
#endif
    return 1;
}

static void night_light_task(void *context)
{
    night_light_state_t state;
    unsigned int log_elapsed_ms = NIGHT_LIGHT_LOG_INTERVAL_MS;
    int previous_led_on = -1;
    int previous_fault = -1;
    int previous_touch_raw = -1;
    int previous_touch = -1;
    int diagnostic_touch_raw = -1;
    unsigned int unchanged_ms = 0U;
    int voltage_mv = 0;
    qosa_gpio_level_e touch_level = QOSA_GPIO_LEVEL_LOW;
    (void)context;
    night_light_reset(&state);
    if (!led_self_test())
    {
        QLOGE("[NIGHT] LED self-test GPIO write failed; continuing sensor diagnostics");
    }

    for (;;)
    {
        int led_on;
        int fault;
        qosa_adc_errcode_e adc_result = qosa_adc_get_volt(NIGHT_LIGHT_ADC_CHANNEL, &voltage_mv);
        qosa_gpio_error_e touch_result = qosa_gpio_get_level(touch_config.gpio_num, &touch_level);
        fault = adc_result != QOSA_ADC_SUCCESS || touch_result != QOSA_GPIO_SUCCESS ||
                voltage_mv < 0 || voltage_mv > 3300;
        if (touch_result == QOSA_GPIO_SUCCESS)
        {
            if (diagnostic_touch_raw != (int)touch_level)
            {
                QLOGI("[NIGHT] Touch raw transition: %d -> %d", diagnostic_touch_raw, (int)touch_level);
                diagnostic_touch_raw = (int)touch_level;
                unchanged_ms = 0U;
            }
            else
            {
                unchanged_ms += NIGHT_LIGHT_POLL_MS;
                if (unchanged_ms >= NIGHT_LIGHT_TOUCH_DIAGNOSTIC_MS)
                {
                    QLOGW("[NIGHT] No touch edge for 15s: PIN%u GPIO%d raw=%d pull=%d. If touching/releasing, check DO (not AO), D3/PIN22, common GND and potentiometer",
                          NIGHT_LIGHT_TOUCH_PIN, (int)touch_config.gpio_num,
                          (int)touch_level, (int)NIGHT_LIGHT_TOUCH_PULL);
                    unchanged_ms = 0U;
                }
            }
        }
        else
        {
            diagnostic_touch_raw = -1;
            unchanged_ms = 0U;
        }
        if (fault)
        {
            night_light_reset(&state);
            led_on = 0;
        }
        else
        {
            int touch_active = night_light_touch_active(touch_level == QOSA_GPIO_LEVEL_HIGH);
            led_on = night_light_update(&state, voltage_mv, touch_active, NIGHT_LIGHT_POLL_MS);
        }
        if (qosa_gpio_set_level(led_config.gpio_num, led_level(led_on)) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[NIGHT] LED write failed: PIN%u", NIGHT_LIGHT_LED_PIN);
        }
        if (log_elapsed_ms >= NIGHT_LIGHT_LOG_INTERVAL_MS ||
            led_on != previous_led_on || fault != previous_fault ||
            (!fault && ((int)touch_level != previous_touch_raw || state.touched != previous_touch)))
        {
            if (fault)
            {
                QLOGW("[NIGHT] Sensor error: adc_ret=%d mv=%d touch_ret=%d; LED requested OFF",
                      (int)adc_result, voltage_mv, (int)touch_result);
            }
            else
            {
                                QLOGI("[NIGHT] Light=%dmV Env=%s TouchRaw=%d Touch=%d LED=%s Armed=%d Mode=TOGGLE",
                      voltage_mv, state.dark ? "DARK" : "BRIGHT", (int)touch_level,
                                            state.touched, led_on ? "ON" : "OFF", state.touch_armed);
            }
            previous_led_on = led_on;
            previous_fault = fault;
            previous_touch_raw = fault ? -1 : (int)touch_level;
            previous_touch = fault ? -1 : state.touched;
            log_elapsed_ms = 0U;
        }
        qosa_task_sleep_ms(NIGHT_LIGHT_POLL_MS);
        log_elapsed_ms += NIGHT_LIGHT_POLL_MS;
    }
}

void night_light_init(void)
{
    qosa_adc_aux_scale_e scale = NIGHT_LIGHT_ADC_SCALE;
    int result;
    if (night_light_task_handle != QOSA_NULL)
    {
        return;
    }
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[NIGHT] Failed to select GPIO 3.3V");
        return;
    }
    if (!configure_gpio(NIGHT_LIGHT_LED_PIN, &led_config, QOSA_GPIO_DIRECTION_OUTPUT,
                         QOSA_GPIO_PULL_NONE, led_level(0)) ||
        !configure_gpio(NIGHT_LIGHT_TOUCH_PIN, &touch_config, QOSA_GPIO_DIRECTION_INPUT,
                         NIGHT_LIGHT_TOUCH_PULL,
                         QOSA_GPIO_LEVEL_LOW))
    {
        return;
    }
    if (qosa_adc_ioctl(NIGHT_LIGHT_ADC_CHANNEL, QOSA_ADC_IOCTL_SET_SCALE, &scale) != QOSA_ADC_SUCCESS)
    {
        QLOGE("[NIGHT] ADC scale setup failed");
        return;
    }
    QLOGI("[NIGHT] ADC=%d TOUCH=PIN%u active_high=%d LED=PIN%u active_high=%d",
          NIGHT_LIGHT_ADC_CHANNEL, NIGHT_LIGHT_TOUCH_PIN, NIGHT_LIGHT_TOUCH_ACTIVE_HIGH,
          NIGHT_LIGHT_LED_PIN, NIGHT_LIGHT_LED_ACTIVE_HIGH);
        QLOGI("[NIGHT] dark=%dmV bright=%dmV dark_voltage_high=%d mode=TOGGLE debounce=%ums",
          NIGHT_LIGHT_DARK_THRESHOLD_MV, NIGHT_LIGHT_BRIGHT_THRESHOLD_MV,
            NIGHT_LIGHT_DARK_VOLTAGE_HIGH, NIGHT_LIGHT_DEBOUNCE_MS);
    result = qosa_task_create(&night_light_task_handle, 2048U, QOSA_PRIORITY_NORMAL,
                              "smart_night_light", night_light_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        night_light_task_handle = QOSA_NULL;
        QLOGE("[NIGHT] Task creation failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "smart_night_light", night_light_init);