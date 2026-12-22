#ifndef COMFORT_LIGHT_H
#define COMFORT_LIGHT_H

#define COMFORT_RGB_RED_PIN 49U
#define COMFORT_RGB_GREEN_PIN 62U
#define COMFORT_RGB_BLUE_PIN 64U
#define COMFORT_RGB_COMMON_ANODE 0
#define COMFORT_AHT20_SDA_PIN 22U
#define COMFORT_AHT20_SCL_PIN 23U
#define COMFORT_TEMP_MAX_TENTHS 280
#define COMFORT_HUM_MAX_TENTHS 700U
#define COMFORT_SAMPLE_INTERVAL_MS 2000U
#define COMFORT_LED_INTERVAL_MS 250U

typedef enum
{
    COMFORT_NORMAL,
    COMFORT_TEMPERATURE_ABNORMAL,
    COMFORT_HUMIDITY_ABNORMAL,
    COMFORT_BOTH_ABNORMAL,
    COMFORT_SENSOR_ERROR
} comfort_state_t;

comfort_state_t comfort_light_classify(int temperature_tenths, unsigned int humidity_tenths);
void comfort_light_init(void);

#endif