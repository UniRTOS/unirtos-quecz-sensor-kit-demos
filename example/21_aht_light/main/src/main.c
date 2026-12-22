#include "comfort_light.h"
#include "aht20_soft_i2c.h"
#include "qosa_gpio.h"
#include "qosa_dev_eigen.h"
#include "qosa_pinctrl.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

static qosa_task_t sensor_task_handle = QOSA_NULL;
static qosa_task_t led_task_handle = QOSA_NULL;
static qosa_pin_cfg_t rgb_config[3];
static volatile comfort_state_t current_state = COMFORT_SENSOR_ERROR;

comfort_state_t comfort_light_classify(int temperature_tenths, unsigned int humidity_tenths)
{
    qosa_bool_t temperature_bad = temperature_tenths > COMFORT_TEMP_MAX_TENTHS;
    qosa_bool_t humidity_bad = humidity_tenths > COMFORT_HUM_MAX_TENTHS;
    if (temperature_bad && humidity_bad)
    {
        return COMFORT_BOTH_ABNORMAL;
    }
    if (temperature_bad)
    {
        return COMFORT_TEMPERATURE_ABNORMAL;
    }
    if (humidity_bad)
    {
        return COMFORT_HUMIDITY_ABNORMAL;
    }
    return COMFORT_NORMAL;
}

static qosa_gpio_level_e rgb_level(qosa_bool_t on)
{
    return (on != COMFORT_RGB_COMMON_ANODE) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static const char *comfort_light_output_name(comfort_state_t state)
{
    switch (state)
    {
        case COMFORT_NORMAL:
            return "GREEN";
        case COMFORT_TEMPERATURE_ABNORMAL:
            return "RED (temperature > limit)";
        case COMFORT_HUMIDITY_ABNORMAL:
            return "BLUE (humidity > limit)";
        case COMFORT_BOTH_ABNORMAL:
            return "PURPLE/RED (both > limits)";
        default:
            return "YELLOW/OFF (sensor error)";
    }
}

static qosa_bool_t rgb_set(qosa_bool_t red, qosa_bool_t green, qosa_bool_t blue)
{
    qosa_bool_t result;
    result = qosa_gpio_set_level(rgb_config[0].gpio_num, rgb_level(red)) == QOSA_GPIO_SUCCESS;
    result = (qosa_gpio_set_level(rgb_config[1].gpio_num, rgb_level(green)) == QOSA_GPIO_SUCCESS) && result;
    result = (qosa_gpio_set_level(rgb_config[2].gpio_num, rgb_level(blue)) == QOSA_GPIO_SUCCESS) && result;
    if (!result)
    {
        QLOGE("RGB write failed: R=PIN%u G=PIN%u B=PIN%u",
              COMFORT_RGB_RED_PIN, COMFORT_RGB_GREEN_PIN, COMFORT_RGB_BLUE_PIN);
    }
    return result;
}

static qosa_bool_t rgb_init(void)
{
    const qosa_uint8_t pins[3] = {COMFORT_RGB_RED_PIN, COMFORT_RGB_GREEN_PIN, COMFORT_RGB_BLUE_PIN};
    unsigned int index;
    for (index = 0U; index < 3U; ++index)
    {
        if (qosa_get_pin_default_cfg(pins[index], &rgb_config[index]) != QOSA_GPIO_SUCCESS ||
            rgb_config[index].gpio_num >= QOSA_GPIO_MAX ||
            qosa_pin_set_func(pins[index], rgb_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(rgb_config[index].gpio_num, QOSA_GPIO_DIRECTION_OUTPUT,
                           QOSA_GPIO_PULL_NONE, rgb_level(QOSA_FALSE)) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("RGB pin init failed: PIN%u", (unsigned int)pins[index]);
            return QOSA_FALSE;
        }
        QLOGI("RGB channel %u: PIN%u -> GPIO%d", index, (unsigned int)pins[index],
              (int)rgb_config[index].gpio_num);
    }
    return QOSA_TRUE;
}

static void led_task(void *context)
{
    qosa_bool_t phase = QOSA_FALSE;
    comfort_state_t previous_state = COMFORT_SENSOR_ERROR;
    comfort_state_t state;
    (void)context;
    for (;;)
    {
        state = current_state;
        if (state != previous_state)
        {
            phase = QOSA_FALSE;
            previous_state = state;
        }
        switch (state)
        {
            case COMFORT_NORMAL:
                (void)rgb_set(QOSA_FALSE, QOSA_TRUE, QOSA_FALSE);
                break;
            case COMFORT_TEMPERATURE_ABNORMAL:
                (void)rgb_set(QOSA_TRUE, QOSA_FALSE, QOSA_FALSE);
                break;
            case COMFORT_HUMIDITY_ABNORMAL:
                (void)rgb_set(QOSA_FALSE, QOSA_FALSE, QOSA_TRUE);
                break;
            case COMFORT_BOTH_ABNORMAL:
                (void)rgb_set(QOSA_TRUE, QOSA_FALSE, !phase);
                break;
            default:
                (void)rgb_set(!phase, !phase, QOSA_FALSE);
                break;
        }
        phase = !phase;
        qosa_task_sleep_ms(COMFORT_LED_INTERVAL_MS);
    }
}

static void sensor_task(void *context)
{
    qosa_bool_t initialized = QOSA_FALSE;
    qosa_int32_t temperature;
    qosa_uint32_t humidity;
    qosa_uint32_t temperature_abs;
    (void)context;
    QLOGI("AHT20 software I2C: SDA=PIN%u SCL=PIN%u address=0x38",
          COMFORT_AHT20_SDA_PIN, COMFORT_AHT20_SCL_PIN);
    for (;;)
    {
        if (!initialized)
        {
            initialized = aht20_soft_i2c_init(COMFORT_AHT20_SDA_PIN, COMFORT_AHT20_SCL_PIN);
        }
        if (initialized && aht20_soft_i2c_read(&temperature, &humidity))
        {
            current_state = comfort_light_classify((int)temperature, (unsigned int)humidity);
            temperature_abs = (qosa_uint32_t)(temperature < 0 ? -temperature : temperature);
            QLOGI("[AHT20] Temperature: %s%u.%u C | Humidity: %u.%u %%RH | State: %d | Expected LED: %s",
                  temperature < 0 ? "-" : "", (unsigned int)(temperature_abs / 10U),
                  (unsigned int)(temperature_abs % 10U), (unsigned int)(humidity / 10U),
                  (unsigned int)(humidity % 10U), (int)current_state,
                  comfort_light_output_name(current_state));
        }
        else
        {
            current_state = COMFORT_SENSOR_ERROR;
            initialized = QOSA_FALSE;
            QLOGW("AHT20 failed: check pin mapping, power and SDA/SCL pull-ups; retrying");
        }
        qosa_task_sleep_ms(COMFORT_SAMPLE_INTERVAL_MS);
    }
}

void comfort_light_init(void)
{
    int result;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("Failed to set GPIO voltage to 3.3V");
    }
    if (led_task_handle == QOSA_NULL)
    {
        if (!rgb_init())
        {
            return;
        }
        result = qosa_task_create(&led_task_handle, 1024U, QOSA_PRIORITY_NORMAL,
                                  "comfort_led", led_task, QOSA_NULL);
        if (result != QOSA_ERROR_OK)
        {
            QLOGE("LED task create failed: %d", result);
            return;
        }
    }
    if (sensor_task_handle == QOSA_NULL)
    {
        result = qosa_task_create(&sensor_task_handle, 2048U, QOSA_PRIORITY_NORMAL,
                                  "comfort_aht20", sensor_task, QOSA_NULL);
        if (result != QOSA_ERROR_OK)
        {
            QLOGE("AHT20 task create failed: %d", result);
        }
    }
}

UNIRTOS_APP_EXPORT(700, "comfort_light", comfort_light_init);