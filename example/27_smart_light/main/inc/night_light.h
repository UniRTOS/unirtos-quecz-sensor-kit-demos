#ifndef NIGHT_LIGHT_H
#define NIGHT_LIGHT_H

typedef struct
{
    int dark;
    int touched;
    int touch_candidate;
    unsigned int debounce_ms;
    int led_on;
    int touch_armed;
} night_light_state_t;

void night_light_reset(night_light_state_t *state);
int night_light_touch_active(int raw_high);
int night_light_update(night_light_state_t *state, int voltage_mv,
                       int touch_active, unsigned int elapsed_ms);
void night_light_init(void);

#endif