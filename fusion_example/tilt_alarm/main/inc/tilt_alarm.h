#ifndef TILT_ALARM_H
#define TILT_ALARM_H

typedef enum {
    TILT_NORMAL,
    TILT_WARNING,
    TILT_TOPPLED,
    TILT_FAULT
} tilt_mode_t;

typedef struct {
    int valid;
    int active;
    int candidate;
    unsigned int stable_ms;
} tilt_input_t;

typedef struct {
    tilt_input_t ky020;
    tilt_input_t ky017;
    tilt_mode_t mode;
    unsigned int phase_ms;
    int led_on;
    int buzzer_on;
} tilt_alarm_t;

void tilt_alarm_reset(tilt_alarm_t *state);
void tilt_alarm_update(tilt_alarm_t *state, int ky020_valid, int ky020_active,
                       int ky017_valid, int ky017_active, unsigned int elapsed_ms);

#endif