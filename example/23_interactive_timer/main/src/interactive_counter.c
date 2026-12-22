#include "interactive_counter.h"
#include "interactive_counter_config.h"

void interactive_counter_input_fault(interactive_counter_t *state)
{
    state->beep_ms = 0U;
    state->debounce_ms = 0U;
    state->candidate = 0;
    state->touched = 0;
    state->armed = 0;
}

void interactive_counter_reset(interactive_counter_t *state)
{
    state->total = 0U;
    state->digit = 0U;
    state->color = 0U;
    interactive_counter_input_fault(state);
}

int interactive_counter_update(interactive_counter_t *state, int active, unsigned int elapsed_ms)
{
    int previously_touched = state->touched;
    state->beep_ms = elapsed_ms >= state->beep_ms ? 0U : state->beep_ms - elapsed_ms;
    active = active != 0;
    if (active != state->candidate)
    {
        state->candidate = active;
        state->debounce_ms = 0U;
    }
    if (state->debounce_ms < COUNTER_DEBOUNCE_MS)
    {
        unsigned int needed_ms = COUNTER_DEBOUNCE_MS - state->debounce_ms;
        state->debounce_ms += elapsed_ms < needed_ms ? elapsed_ms : needed_ms;
    }
    if (state->debounce_ms < COUNTER_DEBOUNCE_MS)
    {
        return 0;
    }
    state->touched = state->candidate;
    if (!state->touched)
    {
        state->armed = 1;
    }
    else if (!previously_touched && state->armed)
    {
        if (state->total < UINT32_MAX)
        {
            ++state->total;
        }
        state->digit = state->total % 10U;
        state->color = (state->color + 1U) % 6U;
        state->beep_ms = COUNTER_BEEP_MS;
        state->armed = 0;
        return 1;
    }
    return 0;
}

unsigned int interactive_counter_segments(unsigned int digit)
{
    static const unsigned char glyphs[10] = {
        0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U,
        0x6DU, 0x7DU, 0x07U, 0x7FU, 0x6FU
    };
    return digit < 10U ? glyphs[digit] : 0U;
}