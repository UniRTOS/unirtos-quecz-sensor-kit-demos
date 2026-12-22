#include "aht20_soft_i2c.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_sys.h"

#define AHT20_ADDRESS 0x38U
#define AHT20_BUSY 0x80U
#define AHT20_CALIBRATED 0x08U
#define I2C_EDGE_DELAY_MS 1U
#define I2C_CLOCK_TIMEOUT_MS 20U

static qosa_pin_cfg_t sda_config;
static qosa_pin_cfg_t scl_config;
static qosa_bool_t bus_ready = QOSA_FALSE;

static void bus_delay(void)
{
    qosa_task_sleep_ms(I2C_EDGE_DELAY_MS);
}

static qosa_bool_t line_set(qosa_gpio_num_e gpio, qosa_bool_t release)
{
    if (release)
    {
        return qosa_gpio_set_direction(gpio, QOSA_GPIO_DIRECTION_INPUT) == QOSA_GPIO_SUCCESS;
    }
    return qosa_gpio_init(gpio, QOSA_GPIO_DIRECTION_OUTPUT,
                          QOSA_GPIO_PULL_UP, QOSA_GPIO_LEVEL_LOW) == QOSA_GPIO_SUCCESS;
}

static qosa_bool_t line_read(qosa_gpio_num_e gpio, qosa_bool_t *high)
{
    qosa_gpio_level_e level;
    if (qosa_gpio_get_level(gpio, &level) != QOSA_GPIO_SUCCESS)
    {
        return QOSA_FALSE;
    }
    *high = (level == QOSA_GPIO_LEVEL_HIGH);
    return QOSA_TRUE;
}

static qosa_bool_t clock_high(void)
{
    qosa_uint32_t elapsed;
    qosa_bool_t high;
    if (!line_set(scl_config.gpio_num, QOSA_TRUE))
    {
        return QOSA_FALSE;
    }
    for (elapsed = 0U; elapsed < I2C_CLOCK_TIMEOUT_MS; ++elapsed)
    {
        if (!line_read(scl_config.gpio_num, &high))
        {
            return QOSA_FALSE;
        }
        if (high)
        {
            bus_delay();
            return QOSA_TRUE;
        }
        qosa_task_sleep_ms(1U);
    }
    return QOSA_FALSE;
}

static qosa_bool_t bus_stop(void)
{
    qosa_bool_t result;
    result = line_set(scl_config.gpio_num, QOSA_FALSE);
    result = line_set(sda_config.gpio_num, QOSA_FALSE) && result;
    bus_delay();
    result = clock_high() && result;
    result = line_set(sda_config.gpio_num, QOSA_TRUE) && result;
    bus_delay();
    return result;
}

static qosa_bool_t bus_start(void)
{
    qosa_bool_t high;
    if (!line_set(sda_config.gpio_num, QOSA_TRUE) || !clock_high() ||
        !line_read(sda_config.gpio_num, &high) || !high)
    {
        return QOSA_FALSE;
    }
    if (!line_set(sda_config.gpio_num, QOSA_FALSE))
    {
        return QOSA_FALSE;
    }
    bus_delay();
    return line_set(scl_config.gpio_num, QOSA_FALSE);
}

static qosa_bool_t bus_write_byte(qosa_uint8_t value)
{
    unsigned int bit;
    qosa_bool_t high;
    for (bit = 0U; bit < 8U; ++bit)
    {
        if (!line_set(sda_config.gpio_num, (value & 0x80U) != 0U))
        {
            return QOSA_FALSE;
        }
        bus_delay();
        if (!clock_high() || !line_set(scl_config.gpio_num, QOSA_FALSE))
        {
            return QOSA_FALSE;
        }
        value <<= 1;
    }
    if (!line_set(sda_config.gpio_num, QOSA_TRUE))
    {
        return QOSA_FALSE;
    }
    bus_delay();
    if (!clock_high() || !line_read(sda_config.gpio_num, &high) ||
        !line_set(scl_config.gpio_num, QOSA_FALSE))
    {
        return QOSA_FALSE;
    }
    return !high;
}

static qosa_bool_t bus_read_byte(qosa_uint8_t *value, qosa_bool_t acknowledge)
{
    unsigned int bit;
    qosa_bool_t high;
    *value = 0U;
    if (!line_set(sda_config.gpio_num, QOSA_TRUE))
    {
        return QOSA_FALSE;
    }
    for (bit = 0U; bit < 8U; ++bit)
    {
        bus_delay();
        if (!clock_high() || !line_read(sda_config.gpio_num, &high) ||
            !line_set(scl_config.gpio_num, QOSA_FALSE))
        {
            return QOSA_FALSE;
        }
        *value = (qosa_uint8_t)((*value << 1) | (high ? 1U : 0U));
    }
    if (!line_set(sda_config.gpio_num, !acknowledge))
    {
        return QOSA_FALSE;
    }
    bus_delay();
    if (!clock_high() || !line_set(scl_config.gpio_num, QOSA_FALSE))
    {
        return QOSA_FALSE;
    }
    return line_set(sda_config.gpio_num, QOSA_TRUE);
}

static qosa_bool_t sensor_write(const qosa_uint8_t *data, unsigned int length)
{
    unsigned int index;
    qosa_bool_t result = bus_start();
    if (result)
    {
        result = bus_write_byte(AHT20_ADDRESS << 1);
    }
    for (index = 0U; result && index < length; ++index)
    {
        result = bus_write_byte(data[index]);
    }
    return bus_stop() && result;
}

static qosa_bool_t sensor_read(qosa_uint8_t *data, unsigned int length)
{
    unsigned int index;
    qosa_bool_t result = bus_start();
    if (result)
    {
        result = bus_write_byte((AHT20_ADDRESS << 1) | 1U);
    }
    for (index = 0U; result && index < length; ++index)
    {
        result = bus_read_byte(&data[index], index + 1U < length);
    }
    return bus_stop() && result;
}

static qosa_bool_t configure_pin(qosa_uint8_t pin, qosa_pin_cfg_t *config)
{
    if (qosa_get_pin_default_cfg(pin, config) != QOSA_GPIO_SUCCESS ||
        config->gpio_num >= QOSA_GPIO_MAX ||
        qosa_pin_set_func(pin, config->gpio_func) != QOSA_PINCTRL_SUCCESS)
    {
        return QOSA_FALSE;
    }
    return qosa_gpio_init(config->gpio_num, QOSA_GPIO_DIRECTION_INPUT,
                          QOSA_GPIO_PULL_UP, QOSA_GPIO_LEVEL_LOW) == QOSA_GPIO_SUCCESS;
}

qosa_bool_t aht20_soft_i2c_init(qosa_uint8_t sda_pin, qosa_uint8_t scl_pin)
{
    const qosa_uint8_t reset[] = {0xBAU};
    const qosa_uint8_t calibrate[] = {0xBEU, 0x08U, 0x00U};
    qosa_uint8_t status;
    unsigned int pulse;
    bus_ready = QOSA_FALSE;
    if (sda_pin == scl_pin || !configure_pin(sda_pin, &sda_config) ||
        !configure_pin(scl_pin, &scl_config))
    {
        return QOSA_FALSE;
    }
    qosa_task_sleep_ms(100U);
    for (pulse = 0U; pulse < 9U; ++pulse)
    {
        if (!line_set(scl_config.gpio_num, QOSA_FALSE))
        {
            return QOSA_FALSE;
        }
        bus_delay();
        if (!clock_high())
        {
            return QOSA_FALSE;
        }
    }
    if (!bus_stop() || !sensor_write(reset, sizeof(reset)))
    {
        return QOSA_FALSE;
    }
    qosa_task_sleep_ms(20U);
    if (!sensor_read(&status, 1U))
    {
        return QOSA_FALSE;
    }
    if ((status & AHT20_CALIBRATED) == 0U)
    {
        if (!sensor_write(calibrate, sizeof(calibrate)))
        {
            return QOSA_FALSE;
        }
        qosa_task_sleep_ms(10U);
        if (!sensor_read(&status, 1U))
        {
            return QOSA_FALSE;
        }
    }
    bus_ready = (status & (AHT20_BUSY | AHT20_CALIBRATED)) == AHT20_CALIBRATED;
    return bus_ready;
}

static qosa_uint8_t sample_crc(const qosa_uint8_t *data)
{
    qosa_uint8_t crc = 0xFFU;
    unsigned int index;
    unsigned int bit;
    for (index = 0U; index < 6U; ++index)
    {
        crc ^= data[index];
        for (bit = 0U; bit < 8U; ++bit)
        {
            crc = (qosa_uint8_t)((crc & 0x80U) ? ((crc << 1) ^ 0x31U) : (crc << 1));
        }
    }
    return crc;
}

qosa_bool_t aht20_soft_i2c_read(qosa_int32_t *temperature_tenths,
                              qosa_uint32_t *humidity_tenths)
{
    const qosa_uint8_t command[] = {0xACU, 0x33U, 0x00U};
    qosa_uint8_t data[7];
    qosa_uint32_t temperature_raw;
    qosa_uint32_t humidity_raw;
    unsigned int attempt;
    if (!bus_ready || temperature_tenths == QOSA_NULL || humidity_tenths == QOSA_NULL ||
        !sensor_write(command, sizeof(command)))
    {
        return QOSA_FALSE;
    }
    qosa_task_sleep_ms(80U);
    for (attempt = 0U; attempt < 5U; ++attempt)
    {
        if (!sensor_read(data, sizeof(data)))
        {
            return QOSA_FALSE;
        }
        if ((data[0] & AHT20_BUSY) == 0U)
        {
            break;
        }
        qosa_task_sleep_ms(20U);
    }
    if ((data[0] & (AHT20_BUSY | AHT20_CALIBRATED)) != AHT20_CALIBRATED ||
        sample_crc(data) != data[6])
    {
        return QOSA_FALSE;
    }
    humidity_raw = ((qosa_uint32_t)data[1] << 12) |
                   ((qosa_uint32_t)data[2] << 4) | (data[3] >> 4);
    temperature_raw = ((qosa_uint32_t)(data[3] & 0x0FU) << 16) |
                      ((qosa_uint32_t)data[4] << 8) | data[5];
    *humidity_tenths = (humidity_raw * 1000U + 524288U) >> 20;
    *temperature_tenths = (qosa_int32_t)((temperature_raw * 2000U + 524288U) >> 20) - 500;
    return QOSA_TRUE;
}