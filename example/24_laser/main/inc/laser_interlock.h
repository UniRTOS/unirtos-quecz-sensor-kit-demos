#ifndef LASER_INTERLOCK_H
#define LASER_INTERLOCK_H

typedef struct {
    int armed;
    int laser_on;
    unsigned int release_ms;
    unsigned int clear_ms;
    unsigned int touch_ms;
} laser_interlock_t;

void laser_interlock_reset(laser_interlock_t *state);
void laser_interlock_update(laser_interlock_t *state, int inputs_valid,
                            int touched, int obstacle, unsigned int elapsed_ms);

#endif