#include "water_config.h"
#include "water_protect.h"

void water_protect_reset(water_protect_t *state)
{
    *state = (water_protect_t){0};
    state->mode = WATER_FAULT;
}

void water_protect_update(water_protect_t *state, int adc_valid, int voltage_mv,
                          int tilt_valid, int tilted, unsigned int elapsed_ms)
{
    water_mode_t next;
    unsigned int half_ms;
    adc_valid = adc_valid && voltage_mv >= 0 && voltage_mv <= WATER_MAX_MV;
    if (adc_valid)
    {
        if (voltage_mv >= WATER_HIGH_MV)
        {
            state->water_high = 1;
        }
        else if (voltage_mv <= WATER_CLEAR_MV)
        {
            state->water_high = 0;
        }
    }
    if (!tilt_valid)
    {
        state->tilt_valid = 0;
        state->tilt_ms = 0U;
    }
    else
    {
        unsigned int remaining;
        tilted = tilted != 0;
        if (state->tilt_candidate != tilted)
        {
            state->tilt_candidate = tilted;
            state->tilt_ms = 0U;
        }
        remaining = WATER_TILT_DEBOUNCE_MS - state->tilt_ms;
        state->tilt_ms += elapsed_ms < remaining ? elapsed_ms : remaining;
        if (state->tilt_ms >= WATER_TILT_DEBOUNCE_MS)
        {
            state->tilt_valid = 1;
            state->tilted = tilted;
        }
    }
    next = !adc_valid || !state->tilt_valid ? WATER_FAULT :
           (state->water_high ? (state->tilted ? WATER_RISK : WATER_HIGH) : WATER_NORMAL);
    half_ms = next == WATER_RISK ? WATER_ALARM_HALF_MS : WATER_FAULT_HALF_MS;
    state->phase_ms = next != state->mode ? 0U :
                      (state->phase_ms + elapsed_ms % (half_ms * 2U)) % (half_ms * 2U);
    state->mode = next;
    state->buzzer_on = (next == WATER_RISK || next == WATER_FAULT) && state->phase_ms < half_ms;
}