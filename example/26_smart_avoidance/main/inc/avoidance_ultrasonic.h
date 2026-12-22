#ifndef AVOIDANCE_ULTRASONIC_H
#define AVOIDANCE_ULTRASONIC_H

#include "qosa_gpio.h"

int avoidance_ultrasonic_init(qosa_gpio_num_e trig, qosa_gpio_num_e echo);
int avoidance_ultrasonic_read(unsigned int *distance_mm);
const char *avoidance_ultrasonic_status(void);

#endif