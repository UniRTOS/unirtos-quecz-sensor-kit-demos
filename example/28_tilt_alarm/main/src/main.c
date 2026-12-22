#include "tilt_alarm.h"
#include "tilt_config.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO
#define TILT_PIN_COUNT 4U

static qosa_task_t tilt_task_handle = QOSA_NULL;
static qosa_pin_cfg_t pin_config[TILT_PIN_COUNT];
static int pin_ready[TILT_PIN_COUNT];
static const qosa_uint8_t physical_pins[TILT_PIN_COUNT] = {
    TILT_BUZZER_PIN, TILT_LED_PIN, TILT_KY020_PIN, TILT_KY017_PIN
};

static qosa_gpio_level_e output_level(unsigned int index, int on)
{
    int active_high = index == 0U ? TILT_BUZZER_ACTIVE_HIGH : TILT_LED_ACTIVE_HIGH;
    return ((on != 0) == (active_high != 0)) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int setup_hardware(void)
{
    unsigned int index;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[TILT] GPIO 3.3V setup failed; outputs unavailable");
        return 0;
    }
    for (index = 0U; index < TILT_PIN_COUNT; ++index)
    {
        unsigned int previous;
        int conflict = 0;
        qosa_gpio_pull_e pull = index < 2U ? QOSA_GPIO_PULL_NONE :
                               (index == 2U ? TILT_KY020_PULL : TILT_KY017_PULL);
        pin_ready[index] = 0;
        if (qosa_get_pin_default_cfg(physical_pins[index], &pin_config[index]) != QOSA_GPIO_SUCCESS ||
            pin_config[index].gpio_num >= QOSA_GPIO_MAX)
        {
            QLOGE("[TILT] PIN%u mapping failed", (unsigned int)physical_pins[index]);
            continue;
        }
        for (previous = 0U; previous < index; ++previous)
        {
            if (physical_pins[index] == physical_pins[previous] ||
                (pin_ready[previous] && pin_config[index].gpio_num == pin_config[previous].gpio_num))
            {
                conflict = 1;
            }
        }
        if (conflict ||
            qosa_pin_set_func(physical_pins[index], pin_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(pin_config[index].gpio_num,
                          index < 2U ? QOSA_GPIO_DIRECTION_OUTPUT : QOSA_GPIO_DIRECTION_INPUT,
                          pull, index < 2U ? output_level(index, 0) : QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[TILT] PIN%u init/conflict failed", (unsigned int)physical_pins[index]);
            continue;
        }
        pin_ready[index] = 1;
        QLOGI("[TILT] PIN%u -> GPIO%d ready", (unsigned int)physical_pins[index],
              (int)pin_config[index].gpio_num);
    }
    return 1;
}

static int write_output(unsigned int index, int on)
{
    return pin_ready[index] &&
           qosa_gpio_set_level(pin_config[index].gpio_num, output_level(index, on)) == QOSA_GPIO_SUCCESS;
}

static void tilt_task(void *context)
{
    static const char *names[] = {"NORMAL", "TILT", "TOPPLED", "FAULT"};
    tilt_alarm_t state;
    unsigned int log_elapsed = TILT_LOG_MS;
    int last_mode = -1;
    int last_buzzer_ok = -1;
    int last_led_ok = -1;
    (void)context;
    if (!setup_hardware())
    {
        return;
    }
    tilt_alarm_reset(&state);
    QLOGI("[TILT] Started KY020_active_high=%d KY017_active_high=%d buzzer_active_high=%d LED_active_high=%d",
          TILT_KY020_ACTIVE_HIGH, TILT_KY017_ACTIVE_HIGH,
          TILT_BUZZER_ACTIVE_HIGH, TILT_LED_ACTIVE_HIGH);
    for (;;)
    {
        qosa_gpio_level_e ky020_raw = QOSA_GPIO_LEVEL_HIGH;
        qosa_gpio_level_e ky017_raw = QOSA_GPIO_LEVEL_HIGH;
        int ky020_valid = pin_ready[2] &&
                          qosa_gpio_get_level(pin_config[2].gpio_num, &ky020_raw) == QOSA_GPIO_SUCCESS;
        int ky017_valid = pin_ready[3] &&
                          qosa_gpio_get_level(pin_config[3].gpio_num, &ky017_raw) == QOSA_GPIO_SUCCESS;
        int ky020_active = (ky020_raw == QOSA_GPIO_LEVEL_HIGH) == (TILT_KY020_ACTIVE_HIGH != 0);
        int ky017_active = (ky017_raw == QOSA_GPIO_LEVEL_HIGH) == (TILT_KY017_ACTIVE_HIGH != 0);
        int buzzer_ok;
        int led_ok;
        tilt_alarm_update(&state, ky020_valid, ky020_active, ky017_valid, ky017_active, TILT_POLL_MS);
        buzzer_ok = write_output(0U, state.buzzer_on);
        led_ok = write_output(1U, state.led_on);
        if (last_mode != (int)state.mode || last_buzzer_ok != buzzer_ok ||
            last_led_ok != led_ok || log_elapsed >= TILT_LOG_MS)
        {
            QLOGI("[TILT] KY020Valid=%d Raw=%d Active=%d KY017Valid=%d Raw=%d Active=%d Mode=%s Beep=%d LED=%d BuzzerOK=%d LedOK=%d",
                  ky020_valid, (int)ky020_raw, state.ky020.valid ? state.ky020.active : -1,
                  ky017_valid, (int)ky017_raw, state.ky017.valid ? state.ky017.active : -1,
                  names[state.mode], state.buzzer_on, state.led_on, buzzer_ok, led_ok);
            if (!buzzer_ok || !led_ok)
            {
                QLOGE("[TILT] Output unavailable; requested indication is not guaranteed");
            }
            last_mode = (int)state.mode;
            last_buzzer_ok = buzzer_ok;
            last_led_ok = led_ok;
            log_elapsed = 0U;
        }
        qosa_task_sleep_ms(TILT_POLL_MS);
        log_elapsed += TILT_POLL_MS;
    }
}

void tilt_demo_init(void)
{
    int result;
    if (tilt_task_handle != QOSA_NULL)
    {
        return;
    }
    result = qosa_task_create(&tilt_task_handle, 4096U, QOSA_PRIORITY_NORMAL,
                              "tilt_alarm", tilt_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        tilt_task_handle = QOSA_NULL;
        QLOGE("[TILT] Task create failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "tilt_alarm", tilt_demo_init);