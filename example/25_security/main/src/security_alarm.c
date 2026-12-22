#include "security_alarm.h"
#include "security_config.h"

static void reset_input(security_input_t *input)
{
    input->candidate = 0;
    input->active = 0;
    input->valid = 0;
    input->stable_ms = 0U;
}

void security_alarm_reset(security_alarm_t *state)
{
    reset_input(&state->door);
    reset_input(&state->ir);
    state->mode = SECURITY_CLEAR;
    state->buzzer_on = 0;
    state->phase_ms = 0U;
}

static void sample_input(security_input_t *input, int valid, int active, unsigned int elapsed_ms)
{
    unsigned int needed;
    if (!valid)
    {
        reset_input(input);
        return;
    }
    active = active != 0;
    if (active != input->candidate)
    {
        input->candidate = active;
        input->stable_ms = 0U;
    }
    needed = SECURITY_DEBOUNCE_MS - input->stable_ms;
    input->stable_ms += elapsed_ms < needed ? elapsed_ms : needed;
    if (input->stable_ms >= SECURITY_DEBOUNCE_MS)
    {
        input->active = active;
        input->valid = 1;
    }
}

void security_alarm_update(security_alarm_t *state, int door_valid, int door_open,
                            int ir_valid, int approach, unsigned int elapsed_ms)
{
    security_mode_t mode;
    unsigned int half_ms;
    sample_input(&state->door, door_valid, door_open, elapsed_ms);
    sample_input(&state->ir, ir_valid, approach, elapsed_ms);
    if (!door_valid || !ir_valid ||
        (state->mode == SECURITY_FAULT && (!state->door.valid || !state->ir.valid)))
    {
        mode = SECURITY_FAULT;
    }
    else if (state->door.valid && state->ir.valid && state->door.active && state->ir.active)
    {
        mode = SECURITY_BOTH;
    }
    else if (state->door.valid && state->door.active)
    {
        mode = SECURITY_DOOR;
    }
    else if (state->ir.valid && state->ir.active)
    {
        mode = SECURITY_APPROACH;
    }
    else
    {
        mode = SECURITY_CLEAR;
    }
    if (mode == SECURITY_CLEAR)
    {
        state->buzzer_on = 0;
        state->phase_ms = 0U;
    }
    else if (mode != state->mode)
    {
        state->buzzer_on = 1;
        state->phase_ms = 0U;
    }
    else
    {
        unsigned int remaining = elapsed_ms;
        half_ms = mode == SECURITY_BOTH ? SECURITY_BOTH_HALF_MS : SECURITY_SINGLE_HALF_MS;
        while (remaining >= half_ms - state->phase_ms)
        {
            remaining -= half_ms - state->phase_ms;
            state->phase_ms = 0U;
            state->buzzer_on = !state->buzzer_on;
        }
        state->phase_ms += remaining;
    }
    state->mode = mode;
}