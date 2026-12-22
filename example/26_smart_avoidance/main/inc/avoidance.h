#ifndef AVOIDANCE_H
#define AVOIDANCE_H

typedef enum {
    AVOID_CLEAR,
    AVOID_OBSTACLE_FAR,
    AVOID_ALARM,
    AVOID_SENSOR_FAULT
} avoidance_state_t;

avoidance_state_t avoidance_decide(int ir_valid, int obstacle, int distance_valid,
                                    unsigned int distance_mm);
int avoidance_echo_mm(unsigned int pulse_us, unsigned int *distance_mm);

#endif