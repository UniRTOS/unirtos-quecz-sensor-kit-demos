#include "avoidance.h"
#include "avoidance_config.h"

avoidance_state_t avoidance_decide(int ir_valid, int obstacle, int distance_valid,
                                    unsigned int distance_mm)
{
    if (!ir_valid)
    {
        return AVOID_SENSOR_FAULT;
    }
    if (!obstacle)
    {
        return AVOID_CLEAR;
    }
    if (!distance_valid || distance_mm < 20U || distance_mm > 4000U)
    {
        return AVOID_SENSOR_FAULT;
    }
    return distance_mm < AVOID_THRESHOLD_MM ? AVOID_ALARM : AVOID_OBSTACLE_FAR;
}

int avoidance_echo_mm(unsigned int pulse_us, unsigned int *distance_mm)
{
    unsigned int measured_mm;
    if (!distance_mm || pulse_us < 116U || pulse_us > 23200U)
    {
        return 0;
    }
    measured_mm = (pulse_us * 10U + 29U) / 58U;
    if (measured_mm < 20U || measured_mm > 4000U)
    {
        return 0;
    }
    *distance_mm = measured_mm;
    return 1;
}