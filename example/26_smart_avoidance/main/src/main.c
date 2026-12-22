#include "avoidance.h"
#include "avoidance_config.h"
#include "avoidance_ultrasonic.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO
#define AVOID_PIN_COUNT 7U
#define AVOID_OUTPUT_FIRST 3U

static qosa_task_t avoidance_task_handle = QOSA_NULL;
static qosa_pin_cfg_t pins[AVOID_PIN_COUNT];
static int ready[AVOID_PIN_COUNT];
static const qosa_uint8_t physical_pins[AVOID_PIN_COUNT] = {
    AVOID_IR_PIN, AVOID_TRIG_PIN, AVOID_ECHO_PIN, AVOID_BUZZER_PIN,
    AVOID_RGB_RED_PIN, AVOID_RGB_GREEN_PIN, AVOID_RGB_BLUE_PIN
};

static qosa_gpio_level_e feedback_level(unsigned int index, int on)
{
    int active_high = index == 3U ? AVOID_BUZZER_ACTIVE_HIGH : AVOID_RGB_ACTIVE_HIGH;
    return ((on != 0) == (active_high != 0)) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int setup_pins(void)
{
    unsigned int index;
    unsigned int previous;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[AVOID] GPIO voltage setup failed");
        return 0;
    }
    for (index = 0U; index < AVOID_PIN_COUNT; ++index)
    {
        qosa_gpio_direction_e direction = index == 0U || index == 2U ?
                                          QOSA_GPIO_DIRECTION_INPUT : QOSA_GPIO_DIRECTION_OUTPUT;
        qosa_gpio_pull_e pull = index == 0U ? QOSA_GPIO_PULL_UP : QOSA_GPIO_PULL_NONE;
        qosa_gpio_level_e initial = index >= AVOID_OUTPUT_FIRST ? feedback_level(index, 0) : QOSA_GPIO_LEVEL_LOW;
        int conflict = 0;
        ready[index] = 0;
        if (qosa_get_pin_default_cfg(physical_pins[index], &pins[index]) != QOSA_GPIO_SUCCESS ||
            pins[index].gpio_num >= QOSA_GPIO_MAX)
        {
            QLOGE("[AVOID] PIN%u mapping failed", (unsigned int)physical_pins[index]);
            continue;
        }
        for (previous = 0U; previous < index; ++previous)
        {
            if (physical_pins[index] == physical_pins[previous] ||
                (ready[previous] && pins[index].gpio_num == pins[previous].gpio_num))
            {
                conflict = 1;
            }
        }
        if (conflict || qosa_pin_set_func(physical_pins[index], pins[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(pins[index].gpio_num, direction, pull, initial) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[AVOID] PIN%u GPIO init/conflict failed", (unsigned int)physical_pins[index]);
            continue;
        }
        ready[index] = 1;
        QLOGI("[AVOID] PIN%u -> GPIO%d ready", (unsigned int)physical_pins[index], (int)pins[index].gpio_num);
    }
    return 1;
}

static void feedback(avoidance_state_t state, int phase)
{
    unsigned int index;
    int requested[4];
    requested[0] = state == AVOID_ALARM && phase;
    requested[1] = (state == AVOID_ALARM && phase) || state == AVOID_SENSOR_FAULT;
    requested[2] = state == AVOID_CLEAR || state == AVOID_SENSOR_FAULT;
    requested[3] = state == AVOID_OBSTACLE_FAR;
    for (index = AVOID_OUTPUT_FIRST; index < AVOID_PIN_COUNT; ++index)
    {
        if (ready[index] && qosa_gpio_set_level(pins[index].gpio_num,
                         feedback_level(index, requested[index - AVOID_OUTPUT_FIRST])) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[AVOID] PIN%u write failed", (unsigned int)physical_pins[index]);
        }
    }
}

static void feedback_self_test(void)
{
    unsigned int index;
    if (!AVOID_STARTUP_SELF_TEST)
    {
        return;
    }
    QLOGI("[AVOID] SELFTEST begin: R/G/B then buzzer, independent of sensors");
    for (index = AVOID_OUTPUT_FIRST; index < AVOID_PIN_COUNT; ++index)
    {
        if (ready[index])
        {
            (void)qosa_gpio_set_level(pins[index].gpio_num, feedback_level(index, 0));
        }
    }
    for (index = 4U; index <= 7U; ++index)
    {
        unsigned int channel = index == 7U ? 3U : index;
        if (!ready[channel])
        {
            QLOGW("[AVOID] SELFTEST PIN%u unavailable", (unsigned int)physical_pins[channel]);
            continue;
        }
        QLOGI("[AVOID] SELFTEST PIN%u ON level=%d", (unsigned int)physical_pins[channel],
              (int)feedback_level(channel, 1));
        if (qosa_gpio_set_level(pins[channel].gpio_num, feedback_level(channel, 1)) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[AVOID] SELFTEST PIN%u ON write failed", (unsigned int)physical_pins[channel]);
        }
        qosa_task_sleep_ms(AVOID_SELF_TEST_MS);
        if (qosa_gpio_set_level(pins[channel].gpio_num, feedback_level(channel, 0)) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[AVOID] SELFTEST PIN%u OFF write failed", (unsigned int)physical_pins[channel]);
        }
    }
    QLOGI("[AVOID] SELFTEST done");
}

static void avoidance_task(void *context)
{
    static const char *state_names[] = {"CLEAR", "FAR", "ALARM", "FAULT"};
    int ultrasonic_ready;
    int previous_state = -1;
    int phase = 0;
    int previous_raw = -1;
    unsigned int ir_static_ms = 0U;
    unsigned int log_elapsed = AVOID_LOG_MS;
    (void)context;
    if (!setup_pins())
    {
        return;
    }
    feedback_self_test();
    ultrasonic_ready = ready[1] && ready[2] &&
                        avoidance_ultrasonic_init(pins[1].gpio_num, pins[2].gpio_num);
    if (!ultrasonic_ready)
    {
        QLOGE("[AVOID] Ultrasonic unavailable: check pins/hardware timer support");
    }
    QLOGI("[AVOID] Started: IR LOW active, threshold=%umm buzzer_active_high=%d RGB_active_high=%d",
          AVOID_THRESHOLD_MM, AVOID_BUZZER_ACTIVE_HIGH, AVOID_RGB_ACTIVE_HIGH);
        QLOGI("[AVOID] Diagnostic measure_always=%d; alarm still requires IR LOW AND near distance",
            AVOID_DIAGNOSTIC_MEASURE_ALWAYS);
    for (;;)
    {
        qosa_gpio_level_e raw = QOSA_GPIO_LEVEL_HIGH;
        unsigned int distance_mm = 0U;
        int ir_valid = ready[0] && qosa_gpio_get_level(pins[0].gpio_num, &raw) == QOSA_GPIO_SUCCESS;
        int obstacle = ir_valid && raw == QOSA_GPIO_LEVEL_LOW;
        int distance_valid = 0;
        int measured = 0;
        avoidance_state_t state;
        if ((obstacle || AVOID_DIAGNOSTIC_MEASURE_ALWAYS) && ultrasonic_ready)
        {
            measured = 1;
            distance_valid = avoidance_ultrasonic_read(&distance_mm);
            ir_valid = ready[0] && qosa_gpio_get_level(pins[0].gpio_num, &raw) == QOSA_GPIO_SUCCESS;
            obstacle = ir_valid && raw == QOSA_GPIO_LEVEL_LOW;
        }
        if (ir_valid && (int)raw == previous_raw)
        {
            ir_static_ms += AVOID_POLL_MS;
            if (ir_static_ms >= AVOID_IR_STATIC_WARN_MS)
            {
                QLOGW("[AVOID] IR unchanged Raw=%d PIN%u: if moving obstacle, check OUT/D4/EN/power/GND/sensitivity",
                      (int)raw, AVOID_IR_PIN);
                ir_static_ms = 0U;
            }
        }
        else
        {
            ir_static_ms = 0U;
        }
        state = avoidance_decide(ir_valid, obstacle, distance_valid, distance_mm);
        if (AVOID_DIAGNOSTIC_MEASURE_ALWAYS && (!ultrasonic_ready || (measured && !distance_valid)))
        {
            state = AVOID_SENSOR_FAULT;
        }
        if ((int)state != previous_state)
        {
            phase = 1;
        }
        else
        {
            phase = !phase;
        }
        feedback(state, phase);
        if ((int)state != previous_state || (ir_valid && (int)raw != previous_raw) || log_elapsed >= AVOID_LOG_MS)
        {
            QLOGI("[AVOID] IRValid=%d Raw=%d Obstacle=%d USReady=%d Measured=%d DistanceValid=%d Distance=%umm State=%s",
                  ir_valid, (int)raw, obstacle, ultrasonic_ready, measured, distance_valid, distance_mm, state_names[state]);
            log_elapsed = 0U;
        }
        previous_state = (int)state;
        previous_raw = ir_valid ? (int)raw : -1;
        qosa_task_sleep_ms(AVOID_POLL_MS);
        log_elapsed += AVOID_POLL_MS;
    }
}

void smart_avoidance_init(void)
{
    int result;
    if (avoidance_task_handle != QOSA_NULL)
    {
        return;
    }
    result = qosa_task_create(&avoidance_task_handle, 4096U, QOSA_PRIORITY_NORMAL,
                              "smart_avoidance", avoidance_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        avoidance_task_handle = QOSA_NULL;
        QLOGE("[AVOID] Task creation failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "smart_avoidance", smart_avoidance_init);