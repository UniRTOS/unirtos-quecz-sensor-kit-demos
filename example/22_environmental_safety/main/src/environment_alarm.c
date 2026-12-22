#include "environment_alarm.h"
#include "environment_config.h"

void environment_alarm_reset(environment_alarm_t *state)
{
    *state = (environment_alarm_t){0};
    state->mode = ENV_FAULT;
}

void environment_alarm_update(environment_alarm_t *state, int adc_valid, int millivolts,
                              int temperature_valid, int temperature_tenths,
                              unsigned int elapsed_ms)
{
    environment_mode_t next;
    unsigned int half_ms;
    int pulse;
    adc_valid = adc_valid && millivolts >= 0 && millivolts <= ENV_ADC_MAX_MV;
    temperature_valid = temperature_valid && temperature_tenths >= -400 && temperature_tenths <= 850;
    if (adc_valid)
    {
        if (millivolts > ENV_FLAME_HIGH_MV) state->flame = 1;
        else if (millivolts <= ENV_FLAME_CLEAR_MV) state->flame = 0;
    }
    if (temperature_valid)
    {
        if (temperature_tenths > ENV_TEMP_HIGH_TENTHS) state->hot = 1;
        else if (temperature_tenths <= ENV_TEMP_CLEAR_TENTHS) state->hot = 0;
    }
    state->fault = !adc_valid || !temperature_valid;
    next = state->flame ? (state->hot ? ENV_SEVERE : ENV_DANGER) :
           (state->fault ? ENV_FAULT : ENV_NORMAL);
    half_ms = next == ENV_SEVERE ? 100U : 500U;
    state->phase_ms = next != state->mode ? 0U :
                      (state->phase_ms + elapsed_ms % (half_ms * 2U)) % (half_ms * 2U);
    state->mode = next;
    pulse = state->phase_ms < half_ms;
    state->red = next == ENV_DANGER || (next == ENV_SEVERE && pulse);
    state->green = next == ENV_NORMAL || next == ENV_DANGER;
    state->blue = next == ENV_FAULT && pulse;
    state->buzzer = next != ENV_NORMAL && pulse;
}