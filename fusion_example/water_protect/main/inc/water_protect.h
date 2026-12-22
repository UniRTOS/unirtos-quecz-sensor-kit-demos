#ifndef WATER_PROTECT_H
#define WATER_PROTECT_H

typedef enum {
    WATER_NORMAL,
    WATER_HIGH,
    WATER_RISK,
    WATER_FAULT
} water_mode_t;

typedef struct {
    int water_high;
    int tilt_valid;
    int tilted;
    int tilt_candidate;
    unsigned int tilt_ms;
    unsigned int phase_ms;
    water_mode_t mode;
    int buzzer_on;
} water_protect_t;

void water_protect_reset(water_protect_t *state);
void water_protect_update(water_protect_t *state, int adc_valid, int voltage_mv,
                          int tilt_valid, int tilted, unsigned int elapsed_ms);

#endif