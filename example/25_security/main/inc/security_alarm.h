#ifndef SECURITY_ALARM_H
#define SECURITY_ALARM_H

typedef enum {
    SECURITY_CLEAR,
    SECURITY_DOOR,
    SECURITY_APPROACH,
    SECURITY_BOTH,
    SECURITY_FAULT
} security_mode_t;

typedef struct {
    int candidate;
    int active;
    int valid;
    unsigned int stable_ms;
} security_input_t;

typedef struct {
    security_input_t door;
    security_input_t ir;
    security_mode_t mode;
    int buzzer_on;
    unsigned int phase_ms;
} security_alarm_t;

void security_alarm_reset(security_alarm_t *state);
void security_alarm_update(security_alarm_t *state, int door_valid, int door_open,
                            int ir_valid, int approach, unsigned int elapsed_ms);

#endif