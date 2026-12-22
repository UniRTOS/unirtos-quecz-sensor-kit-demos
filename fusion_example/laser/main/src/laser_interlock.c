#include "laser_interlock.h"
#include "laser_config.h"

static unsigned int qualify(unsigned int value, unsigned int elapsed_ms)
{
    unsigned int needed = LASER_QUALIFY_MS - value;
    return value + (elapsed_ms < needed ? elapsed_ms : needed);
}

void laser_interlock_reset(laser_interlock_t *state)
{
    state->armed = 0;
    state->laser_on = 0;
    state->release_ms = 0U;
    state->clear_ms = 0U;
    state->touch_ms = 0U;
}

void laser_interlock_update(laser_interlock_t *state, int inputs_valid,
                            int touched, int obstacle, unsigned int elapsed_ms)
{
    (void)obstacle;
    if (!inputs_valid)
    {
        laser_interlock_reset(state);
        return;
    }
    state->clear_ms = qualify(state->clear_ms, elapsed_ms);
    if (!touched)
    {
        state->laser_on = 0;
        state->touch_ms = 0U;
        state->release_ms = qualify(state->release_ms, elapsed_ms);
        state->armed = state->release_ms >= LASER_QUALIFY_MS;
        return;
    }
    state->release_ms = 0U;
    if (!state->armed)
    {
        state->laser_on = 0;
        return;
    }
    state->touch_ms = qualify(state->touch_ms, elapsed_ms);
    state->laser_on = state->touch_ms >= LASER_QUALIFY_MS;
}