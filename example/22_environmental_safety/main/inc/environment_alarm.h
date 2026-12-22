#ifndef ENVIRONMENT_ALARM_H
#define ENVIRONMENT_ALARM_H

typedef enum {
    ENV_NORMAL,
    ENV_DANGER,
    ENV_SEVERE,
    ENV_FAULT
} environment_mode_t;

typedef struct {
    int flame;
    int hot;
    int fault;
    environment_mode_t mode;
    unsigned int phase_ms;
    int red;
    int green;
    int blue;
    int buzzer;
} environment_alarm_t;

void environment_alarm_reset(environment_alarm_t *state);
void environment_alarm_update(environment_alarm_t *state, int adc_valid, int millivolts,
                              int temperature_valid, int temperature_tenths,
                              unsigned int elapsed_ms);

#endif