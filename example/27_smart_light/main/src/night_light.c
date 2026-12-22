#include "night_light.h"
#include "night_light_config.h"

int night_light_touch_active(int raw_high)
{
    return (raw_high != 0) == NIGHT_LIGHT_TOUCH_ACTIVE_HIGH;
}

void night_light_reset(night_light_state_t *state)
{
    state->dark = 0;
    state->touched = 0;
    state->touch_candidate = 0;
    state->debounce_ms = 0U;
    state->led_on = 0;
    state->touch_armed = 0;
}

int night_light_update(night_light_state_t *state, int voltage_mv,
                       int touch_active, unsigned int elapsed_ms)
{
    int previously_touched = state->touched;
    if (voltage_mv < 0)
    {
        night_light_reset(state);
        return 0;
    }
#if NIGHT_LIGHT_DARK_VOLTAGE_HIGH
    if (voltage_mv >= NIGHT_LIGHT_DARK_THRESHOLD_MV)
    {
        state->dark = 1;
    }
    else if (voltage_mv <= NIGHT_LIGHT_BRIGHT_THRESHOLD_MV)
    {
        state->dark = 0;
    }
#else
    if (voltage_mv <= NIGHT_LIGHT_DARK_THRESHOLD_MV)
    {
        state->dark = 1;
    }
    else if (voltage_mv >= NIGHT_LIGHT_BRIGHT_THRESHOLD_MV)
    {
        state->dark = 0;
    }
#endif
    touch_active = touch_active != 0;
    if (state->touch_candidate != touch_active)
    {
        state->touch_candidate = touch_active;
        state->debounce_ms = 0U;
    }
    if (state->debounce_ms < NIGHT_LIGHT_DEBOUNCE_MS)
    {
        unsigned int needed_ms = NIGHT_LIGHT_DEBOUNCE_MS - state->debounce_ms;
        state->debounce_ms += elapsed_ms < needed_ms ? elapsed_ms : needed_ms;
    }
    if (state->debounce_ms >= NIGHT_LIGHT_DEBOUNCE_MS)
    {
        state->touched = state->touch_candidate;
    }
    if (!state->dark)
    {
        state->led_on = 0;
        state->touch_armed = 0;
    }
    else if (state->debounce_ms >= NIGHT_LIGHT_DEBOUNCE_MS)
    {
        if (!state->touched)
        {
            state->touch_armed = 1;
        }
        else if (!previously_touched && state->touch_armed)
        {
            state->led_on = !state->led_on;
            state->touch_armed = 0;
        }
    }
    return state->led_on;
}