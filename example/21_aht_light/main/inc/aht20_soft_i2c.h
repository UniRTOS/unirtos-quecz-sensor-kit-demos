#ifndef AHT20_SOFT_I2C_H
#define AHT20_SOFT_I2C_H

#include "qosa_def.h"

qosa_bool_t aht20_soft_i2c_init(qosa_uint8_t sda_pin, qosa_uint8_t scl_pin);
qosa_bool_t aht20_soft_i2c_read(qosa_int32_t *temperature_tenths,
                              qosa_uint32_t *humidity_tenths);

#endif