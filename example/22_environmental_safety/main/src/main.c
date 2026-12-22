#include "environment_config.h"
#include "environment_alarm.h"
#include "aht20_soft_i2c.h"
#include "qosa_adc.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

typedef struct {
    int valid;
    qosa_int32_t temperature;
    qosa_uint32_t humidity;
    unsigned int age_ms;
} environment_sample_t;

static qosa_task_t monitor_handle = QOSA_NULL;
static qosa_task_t aht_handle = QOSA_NULL;
static qosa_mutex_t sample_mutex = QOSA_NULL;
static environment_sample_t sample;
static qosa_pin_cfg_t outputs[4];
static int output_ready[4];
static const qosa_uint8_t pins[6] = {
    ENV_BUZZER_PIN, ENV_RED_PIN, ENV_GREEN_PIN, ENV_BLUE_PIN,
    ENV_AHT_SDA_PIN, ENV_AHT_SCL_PIN
};

static qosa_gpio_level_e output_level(unsigned int index, int on)
{
    int active_high = index == 0U ? ENV_BUZZER_ACTIVE_HIGH : ENV_RGB_ACTIVE_HIGH;
    return ((on != 0) == (active_high != 0)) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int check_pin_map(void)
{
    qosa_pin_cfg_t maps[6];
    unsigned int index;
    unsigned int previous;
    for (index = 0U; index < 6U; ++index)
    {
        if (qosa_get_pin_default_cfg(pins[index], &maps[index]) != QOSA_GPIO_SUCCESS ||
            maps[index].gpio_num >= QOSA_GPIO_MAX) return 0;
        for (previous = 0U; previous < index; ++previous)
        {
            if (pins[index] == pins[previous] || maps[index].gpio_num == maps[previous].gpio_num) return 0;
        }
        if (index < 4U) outputs[index] = maps[index];
    }
    return 1;
}

static void aht_task(void *context)
{
    int ready = 0;
    (void)context;
    for (;;)
    {
        qosa_int32_t temperature = 0;
        qosa_uint32_t humidity = 0U;
        int valid;
        if (!ready) ready = aht20_soft_i2c_init(ENV_AHT_SDA_PIN, ENV_AHT_SCL_PIN);
        valid = ready && aht20_soft_i2c_read(&temperature, &humidity) &&
                temperature >= -400 && temperature <= 850 && humidity <= 1000U;
        if (!valid) ready = 0;
        if (qosa_mutex_lock(sample_mutex, 100U) == QOSA_ERROR_OK)
        {
            sample.valid = valid;
            sample.temperature = temperature;
            sample.humidity = humidity;
            sample.age_ms = 0U;
            (void)qosa_mutex_unlock(sample_mutex);
        }
        qosa_task_sleep_ms(ENV_AHT_INTERVAL_MS);
    }
}

static void monitor_task(void *context)
{
    static const char *names[] = {"NORMAL", "DANGER", "SEVERE", "FAULT"};
    environment_alarm_t state;
    qosa_adc_aux_scale_e scale = ENV_FLAME_SCALE;
    unsigned int index;
    unsigned int log_elapsed = ENV_LOG_MS;
    int adc_ready = 0;
    int last_mode = -1;
    int last_fault = -1;
    unsigned int last_output_ok = 0U;
    (void)context;
    for (index = 0U; index < 4U; ++index)
    {
        output_ready[index] =
            qosa_pin_set_func(pins[index], outputs[index].gpio_func) == QOSA_PINCTRL_SUCCESS &&
            qosa_gpio_init(outputs[index].gpio_num, QOSA_GPIO_DIRECTION_OUTPUT,
                          QOSA_GPIO_PULL_NONE, output_level(index, 0)) == QOSA_GPIO_SUCCESS;
        QLOGI("[ENV] PIN%u GPIO%d Ready=%d", (unsigned int)pins[index],
              (int)outputs[index].gpio_num, output_ready[index]);
    }
    if (qosa_task_create(&aht_handle, 4096U, QOSA_PRIORITY_NORMAL, "env_aht20", aht_task, QOSA_NULL) != QOSA_ERROR_OK)
    {
        aht_handle = QOSA_NULL;
        QLOGE("[ENV] AHT task creation failed; temperature unavailable");
    }
    environment_alarm_reset(&state);
    QLOGI("[ENV] Started ADC=%d flame>%dmV clear<=%dmV temp>%d tenthsC clear<=%d; calibrate before use",
          ENV_FLAME_ADC, ENV_FLAME_HIGH_MV, ENV_FLAME_CLEAR_MV,
          ENV_TEMP_HIGH_TENTHS, ENV_TEMP_CLEAR_TENTHS);
    for (;;)
    {
        environment_sample_t current = {0};
        int millivolts = -1;
        int adc_valid;
        int requested[4];
        unsigned int output_ok = 0U;
        if (!adc_ready) adc_ready = qosa_adc_ioctl(ENV_FLAME_ADC, QOSA_ADC_IOCTL_SET_SCALE, &scale) == QOSA_ADC_SUCCESS;
        adc_valid = adc_ready && qosa_adc_get_volt(ENV_FLAME_ADC, &millivolts) == QOSA_ADC_SUCCESS &&
                    millivolts >= 0 && millivolts <= ENV_ADC_MAX_MV;
        if (qosa_mutex_try_lock(sample_mutex) == QOSA_ERROR_OK)
        {
            if (sample.age_ms < ENV_AHT_STALE_MS) sample.age_ms += ENV_POLL_MS;
            if (sample.age_ms >= ENV_AHT_STALE_MS) sample.valid = 0;
            current = sample;
            (void)qosa_mutex_unlock(sample_mutex);
        }
        environment_alarm_update(&state, adc_valid, millivolts, current.valid,
                                  current.temperature, ENV_POLL_MS);
        requested[0] = state.buzzer;
        requested[1] = state.red;
        requested[2] = state.green;
        requested[3] = state.blue;
        for (index = 0U; index < 4U; ++index)
        {
            if (output_ready[index] && qosa_gpio_set_level(outputs[index].gpio_num,
                output_level(index, requested[index])) == QOSA_GPIO_SUCCESS) output_ok |= 1U << index;
        }
        if (last_mode != (int)state.mode || last_fault != state.fault ||
            last_output_ok != output_ok || log_elapsed >= ENV_LOG_MS)
        {
            QLOGI("[ENV] ADCValid=%d mV=%d Flame=%d AHTValid=%d TempTenths=%d RHTenths=%u AgeMs=%u Hot=%d Mode=%s Fault=%d Beep=%d OutputOK=0x%x",
                  adc_valid, millivolts, state.flame, current.valid, (int)current.temperature,
                  (unsigned int)current.humidity, current.age_ms, state.hot,
                  names[state.mode], state.fault, state.buzzer, output_ok);
            if (output_ok != 15U) QLOGE("[ENV] Output failure; indication is not guaranteed");
            last_mode = (int)state.mode;
            last_fault = state.fault;
            last_output_ok = output_ok;
            log_elapsed = 0U;
        }
        qosa_task_sleep_ms(ENV_POLL_MS);
        log_elapsed += ENV_POLL_MS;
    }
}

void environmental_safety_init(void)
{
    if (monitor_handle != QOSA_NULL) return;
    if (!check_pin_map())
    {
        QLOGE("[ENV] Invalid/conflicting PIN mapping; startup blocked");
        return;
    }
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[ENV] GPIO voltage setup failed");
        return;
    }
    if (sample_mutex == QOSA_NULL && qosa_mutex_create(&sample_mutex) != QOSA_ERROR_OK)
    {
        sample_mutex = QOSA_NULL;
        QLOGE("[ENV] Mutex create failed");
        return;
    }
    if (qosa_task_create(&monitor_handle, 4096U, QOSA_PRIORITY_NORMAL,
                         "environment", monitor_task, QOSA_NULL) != QOSA_ERROR_OK)
    {
        monitor_handle = QOSA_NULL;
        QLOGE("[ENV] Monitor task creation failed");
    }
}

UNIRTOS_APP_EXPORT(700, "environmental_safety", environmental_safety_init);