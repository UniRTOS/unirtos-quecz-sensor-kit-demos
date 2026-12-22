#include "tilt_alarm.h"
#include "tilt_config.h"

static void update_input(tilt_input_t *input, int valid, int active,
                         unsigned int elapsed_ms)
{
    if (!valid)
    {
        *input = (tilt_input_t){0};
        return;
    }
    active = active != 0;
    if (input->candidate != active)
    {
        input->candidate = active;
        input->stable_ms = 0U;
    }
    if (input->stable_ms < TILT_DEBOUNCE_MS)
    {
        unsigned int remaining = TILT_DEBOUNCE_MS - input->stable_ms;
        input->stable_ms += elapsed_ms < remaining ? elapsed_ms : remaining;
    }
    if (input->stable_ms >= TILT_DEBOUNCE_MS)
    {
        input->active = active;
        input->valid = 1;
    }
}

void tilt_alarm_reset(tilt_alarm_t *state)
{
    *state = (tilt_alarm_t){0};
    state->mode = TILT_FAULT;
}

void tilt_alarm_update(tilt_alarm_t *state, int ky020_valid, int ky020_active,
                       int ky017_valid, int ky017_active, unsigned int elapsed_ms)
{
    tilt_mode_t next_mode;
    unsigned int half_ms;
    update_input(&state->ky020, ky020_valid, ky020_active, elapsed_ms);
    update_input(&state->ky017, ky017_valid, ky017_active, elapsed_ms);
    if (!state->ky020.valid || !state->ky017.valid)
    {
        next_mode = TILT_FAULT;
    }
    else if (state->ky020.active && state->ky017.active)
    {
        next_mode = TILT_TOPPLED;
    }
    else if (state->ky020.active || state->ky017.active)
    {
        next_mode = TILT_WARNING;
    }
    else
    {
        next_mode = TILT_NORMAL;
    }
    half_ms = next_mode == TILT_TOPPLED ? TILT_ALARM_HALF_MS :
              (next_mode == TILT_FAULT ? TILT_FAULT_HALF_MS : TILT_WARNING_HALF_MS);
    if (next_mode != state->mode)
    {
        state->phase_ms = 0U;
    }
    else
    {
        unsigned int period_ms = half_ms * 2U;
        state->phase_ms = (state->phase_ms + elapsed_ms % period_ms) % period_ms;
    }
    state->mode = next_mode;
    state->led_on = next_mode == TILT_TOPPLED ||
                    ((next_mode == TILT_WARNING || next_mode == TILT_FAULT) &&
                     state->phase_ms < half_ms);
    state->buzzer_on = (next_mode == TILT_TOPPLED || next_mode == TILT_FAULT) &&
                       state->phase_ms < half_ms;
}