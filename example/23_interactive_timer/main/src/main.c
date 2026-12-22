#include "interactive_counter.h"
#include "interactive_counter_config.h"
#include "qosa_gpio.h"
#include "qosa_dev_eigen.h"
#include "qosa_pinctrl.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO
#define COUNTER_OUTPUT_COUNT 12U
#define COUNTER_BUZZER_INDEX 8U
#define COUNTER_RGB_INDEX 9U

static qosa_task_t counter_task_handle = QOSA_NULL;
static qosa_pin_cfg_t touch_config;
static qosa_pin_cfg_t output_config[COUNTER_OUTPUT_COUNT];
static unsigned int initialized_outputs;
static unsigned char output_ready[COUNTER_OUTPUT_COUNT];
static const qosa_uint8_t output_pins[COUNTER_OUTPUT_COUNT] = {
    COUNTER_SEG_A_PIN, COUNTER_SEG_B_PIN, COUNTER_SEG_C_PIN, COUNTER_SEG_D_PIN,
    COUNTER_SEG_E_PIN, COUNTER_SEG_F_PIN, COUNTER_SEG_G_PIN, COUNTER_SEG_DP_PIN,
    COUNTER_BUZZER_PIN, COUNTER_RGB_RED_PIN, COUNTER_RGB_GREEN_PIN, COUNTER_RGB_BLUE_PIN
};

static int output_active_high(unsigned int index)
{
    if (index < COUNTER_BUZZER_INDEX)
    {
        return COUNTER_SEG_ACTIVE_HIGH;
    }
    return index == COUNTER_BUZZER_INDEX ? COUNTER_BUZZER_ACTIVE_HIGH : COUNTER_RGB_ACTIVE_HIGH;
}

static qosa_gpio_level_e output_level(unsigned int index, int on)
{
    return ((on != 0) == output_active_high(index)) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int write_output(unsigned int index, int on)
{
    qosa_gpio_error_e result;
    if (!output_ready[index])
    {
        return 0;
    }
    result = qosa_gpio_set_level(output_config[index].gpio_num, output_level(index, on));
    if (result != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[COUNT] GPIO write failed: PIN%u ret=%d", (unsigned int)output_pins[index], (int)result);
        return 0;
    }
    return 1;
}

static void outputs_off(void)
{
    unsigned int index;
    for (index = 0U; index < initialized_outputs; ++index)
    {
        (void)write_output(index, 0);
    }
}

static int prepare_hardware(void)
{
    unsigned int index;
    unsigned int previous;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[COUNT] GPIO 3.3V setup failed");
        return 0;
    }
    initialized_outputs = 0U;
    for (index = 0U; index < COUNTER_OUTPUT_COUNT; ++index)
    {
        if (output_pins[index] == COUNTER_TOUCH_PIN)
        {
            QLOGE("[COUNT] Touch/output PIN conflict: %u", (unsigned int)output_pins[index]);
            return 0;
        }
        for (previous = 0U; previous < index; ++previous)
        {
            if (output_pins[index] == output_pins[previous])
            {
                QLOGE("[COUNT] Duplicate output PIN%u", (unsigned int)output_pins[index]);
                return 0;
            }
        }
        if (qosa_get_pin_default_cfg(output_pins[index], &output_config[index]) != QOSA_GPIO_SUCCESS ||
            output_config[index].gpio_num >= QOSA_GPIO_MAX ||
            qosa_pin_set_func(output_pins[index], output_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(output_config[index].gpio_num, QOSA_GPIO_DIRECTION_OUTPUT,
                           QOSA_GPIO_PULL_NONE, output_level(index, 0)) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[COUNT] Output init failed: PIN%u", (unsigned int)output_pins[index]);
            continue;
        }
        output_ready[index] = 1U;
        initialized_outputs = index + 1U;
        QLOGI("[COUNT] Output %u: PIN%u -> GPIO%d", index,
              (unsigned int)output_pins[index], (int)output_config[index].gpio_num);
    }
    if (qosa_get_pin_default_cfg(COUNTER_TOUCH_PIN, &touch_config) != QOSA_GPIO_SUCCESS ||
        touch_config.gpio_num >= QOSA_GPIO_MAX ||
        qosa_pin_set_func(COUNTER_TOUCH_PIN, touch_config.gpio_func) != QOSA_PINCTRL_SUCCESS ||
        qosa_gpio_init(touch_config.gpio_num, QOSA_GPIO_DIRECTION_INPUT,
                       COUNTER_TOUCH_PULL, QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[COUNT] Touch init failed: PIN%u", COUNTER_TOUCH_PIN);
        return 0;
    }
    return 1;
}

static void feedback_self_test(void)
{
    unsigned int channel;
    if (!COUNTER_STARTUP_SELF_TEST)
    {
        return;
    }
    outputs_off();
    QLOGI("[COUNT] SELFTEST begin: R, G, B then buzzer; no touch required");
    for (channel = 0U; channel < 3U; ++channel)
    {
        QLOGI("[COUNT] SELFTEST RGB channel=%u PIN%u HIGH", channel,
              (unsigned int)output_pins[COUNTER_RGB_INDEX + channel]);
        (void)write_output(COUNTER_RGB_INDEX + channel, 1);
        qosa_task_sleep_ms(COUNTER_SELF_TEST_MS);
        (void)write_output(COUNTER_RGB_INDEX + channel, 0);
    }
    if (COUNTER_BUZZER_ENABLED)
    {
        QLOGI("[COUNT] SELFTEST buzzer PIN%u active_high=%d", COUNTER_BUZZER_PIN, COUNTER_BUZZER_ACTIVE_HIGH);
        (void)write_output(COUNTER_BUZZER_INDEX, 1);
        qosa_task_sleep_ms(COUNTER_BEEP_MS);
        (void)write_output(COUNTER_BUZZER_INDEX, 0);
    }
    QLOGI("[COUNT] SELFTEST done; release touch before counting");
}

static int refresh_outputs(const interactive_counter_t *state, int fault)
{
    static const unsigned char colors[6] = {2U, 4U, 1U, 6U, 3U, 5U};
    unsigned int segments = interactive_counter_segments(state->digit);
    unsigned int color = fault ? 0U : colors[state->color];
    unsigned int index;
    int result = 1;
    for (index = 0U; index < 8U; ++index)
    {
        result = write_output(index, (segments & (1U << index)) != 0U) && result;
    }
    result = write_output(COUNTER_BUZZER_INDEX,
                          COUNTER_BUZZER_ENABLED && !fault && state->beep_ms > 0U) && result;
    for (index = 0U; index < 3U; ++index)
    {
        result = write_output(COUNTER_RGB_INDEX + index, (color & (4U >> index)) != 0U) && result;
    }
    return result;
}

static void counter_task(void *context)
{
    interactive_counter_t state;
    unsigned int log_elapsed = COUNTER_LOG_MS;
    int previous_raw = -1;
    int previous_fault = -1;
    int touch_ready;
    (void)context;
    touch_ready = prepare_hardware();
    feedback_self_test();
    interactive_counter_reset(&state);
    for (;;)
    {
        qosa_gpio_level_e raw = QOSA_GPIO_LEVEL_HIGH;
        qosa_gpio_error_e result = QOSA_GPIO_SUCCESS;
        int fault = !touch_ready;
        int counted = 0;
        if (touch_ready)
        {
            result = qosa_gpio_get_level(touch_config.gpio_num, &raw);
            fault = result != QOSA_GPIO_SUCCESS;
        }
        if (fault)
        {
            interactive_counter_input_fault(&state);
        }
        else
        {
            int active = (raw == QOSA_GPIO_LEVEL_HIGH) == COUNTER_TOUCH_ACTIVE_HIGH;
            counted = interactive_counter_update(&state, active, COUNTER_POLL_MS);
        }
        if (!refresh_outputs(&state, fault))
        {
            if (log_elapsed >= COUNTER_LOG_MS)
            {
                QLOGW("[COUNT] Output unavailable; healthy channels remain active");
            }
        }
        if (counted || fault != previous_fault || (!fault && (int)raw != previous_raw) || log_elapsed >= COUNTER_LOG_MS)
        {
            if (fault)
            {
                    QLOGW("[COUNT] Touch unavailable: initialized=%d ret=%d; count retained, release required",
                        touch_ready, (int)result);
            }
            else
            {
                QLOGI("[COUNT] Total=%lu Digit=%u Raw=%d Touch=%d Armed=%d Beep=%ums Color=%u Event=%d",
                      (unsigned long)state.total, state.digit, (int)raw, state.touched,
                      state.armed, state.beep_ms, state.color, counted);
            }
            previous_raw = fault ? -1 : (int)raw;
            previous_fault = fault;
            log_elapsed = 0U;
        }
        qosa_task_sleep_ms(COUNTER_POLL_MS);
        log_elapsed += COUNTER_POLL_MS;
    }
}

void interactive_counter_init(void)
{
    int result;
    if (counter_task_handle != QOSA_NULL)
    {
        return;
    }
    QLOGI("[COUNT] KY036=PIN%u active_high=%d; JY005 active_high=%d; buzzer=PIN%u RGB=%u/%u/%u",
          COUNTER_TOUCH_PIN, COUNTER_TOUCH_ACTIVE_HIGH, COUNTER_SEG_ACTIVE_HIGH,
          COUNTER_BUZZER_PIN, COUNTER_RGB_RED_PIN, COUNTER_RGB_GREEN_PIN, COUNTER_RGB_BLUE_PIN);
    QLOGI("[COUNT] Release touch first; display=total modulo 10; active buzzer pulse=%ums", COUNTER_BEEP_MS);
    result = qosa_task_create(&counter_task_handle, 3072U, QOSA_PRIORITY_NORMAL,
                              "interactive_count", counter_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        counter_task_handle = QOSA_NULL;
        outputs_off();
        QLOGE("[COUNT] Task creation failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "interactive_counter", interactive_counter_init);