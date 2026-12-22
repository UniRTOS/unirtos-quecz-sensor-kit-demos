#ifndef INTERACTIVE_COUNTER_H
#define INTERACTIVE_COUNTER_H

#include <stdint.h>

typedef struct
{
    uint32_t total;
    unsigned int digit;
    unsigned int color;
    unsigned int beep_ms;
    unsigned int debounce_ms;
    int candidate;
    int touched;
    int armed;
} interactive_counter_t;

void interactive_counter_reset(interactive_counter_t *state);
void interactive_counter_input_fault(interactive_counter_t *state);
int interactive_counter_update(interactive_counter_t *state, int active, unsigned int elapsed_ms);
unsigned int interactive_counter_segments(unsigned int digit);
void interactive_counter_init(void);

#endif