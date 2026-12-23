#include "security_alarm.h"
#include "security_config.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO
#define SECURITY_PIN_COUNT 3U

static qosa_task_t security_task_handle = QOSA_NULL;
static qosa_pin_cfg_t pin_config[SECURITY_PIN_COUNT];
static int pin_ready[SECURITY_PIN_COUNT];
static const qosa_uint8_t physical_pins[SECURITY_PIN_COUNT] = {
    SECURITY_DOOR_PIN, SECURITY_IR_PIN, SECURITY_BUZZER_PIN
};

static qosa_gpio_level_e buzzer_level(int on)
{
    return ((on != 0) == (SECURITY_BUZZER_ACTIVE_HIGH != 0)) ?
           QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int setup_hardware(void)
{
    unsigned int index;
    unsigned int previous;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[SEC] GPIO 3.3V setup failed");
        return 0;
    }
    for (index = 0U; index < SECURITY_PIN_COUNT; ++index)
    {
        int conflict = 0;
        pin_ready[index] = 0;
        if (qosa_get_pin_default_cfg(physical_pins[index], &pin_config[index]) != QOSA_GPIO_SUCCESS ||
            pin_config[index].gpio_num >= QOSA_GPIO_MAX)
        {
            QLOGE("[SEC] PIN%u mapping failed", (unsigned int)physical_pins[index]);
            continue;
        }
        for (previous = 0U; previous < index; ++previous)
        {
            if (physical_pins[index] == physical_pins[previous] ||
                (pin_ready[previous] && pin_config[index].gpio_num == pin_config[previous].gpio_num))
            {
                conflict = 1;
            }
        }
        if (conflict ||
            qosa_pin_set_func(physical_pins[index], pin_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(pin_config[index].gpio_num,
                          index == 2U ? QOSA_GPIO_DIRECTION_OUTPUT : QOSA_GPIO_DIRECTION_INPUT,
                          index == 2U ? QOSA_GPIO_PULL_NONE : QOSA_GPIO_PULL_UP,
                          index == 2U ? buzzer_level(0) : QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[SEC] PIN%u init/conflict failed", (unsigned int)physical_pins[index]);
            continue;
        }
        pin_ready[index] = 1;
        QLOGI("[SEC] PIN%u -> GPIO%d ready", (unsigned int)physical_pins[index],
              (int)pin_config[index].gpio_num);
    }
    return 1;
}

static void security_task(void *context)
{
    static const char *names[] = {"CLEAR", "DOOR", "APPROACH", "BOTH_FAST", "FAULT"};
    security_alarm_t state;
    int last_door_raw = -1;
    int last_ir_raw = -1;
    int last_door_valid = -1;
    int last_ir_valid = -1;
    int last_mode = -1;
    int previous_request = -1;
    unsigned int log_elapsed = SECURITY_LOG_MS;
    (void)context;
    if (!setup_hardware())
    {
        return;
    }
    security_alarm_reset(&state);
    QLOGI("[SEC] Started door_open_high=%d IR_active_high=%d buzzer_active_high=%d",
          SECURITY_DOOR_OPEN_HIGH, SECURITY_IR_ACTIVE_HIGH, SECURITY_BUZZER_ACTIVE_HIGH);
    QLOGI("[SEC] Single=%ums ON/OFF, both=%ums ON/OFF; input failures alarm slowly",
          SECURITY_SINGLE_HALF_MS, SECURITY_BOTH_HALF_MS);
    for (;;)
    {
        qosa_gpio_level_e door_raw = QOSA_GPIO_LEVEL_HIGH;
        qosa_gpio_level_e ir_raw = QOSA_GPIO_LEVEL_HIGH;
        int door_valid = pin_ready[0] &&
                         qosa_gpio_get_level(pin_config[0].gpio_num, &door_raw) == QOSA_GPIO_SUCCESS;
        int ir_valid = pin_ready[1] &&
                       qosa_gpio_get_level(pin_config[1].gpio_num, &ir_raw) == QOSA_GPIO_SUCCESS;
        int door_open = (door_raw == QOSA_GPIO_LEVEL_HIGH) == (SECURITY_DOOR_OPEN_HIGH != 0);
        int approach = (ir_raw == QOSA_GPIO_LEVEL_HIGH) == (SECURITY_IR_ACTIVE_HIGH != 0);
        security_alarm_update(&state, door_valid, door_open, ir_valid, approach, SECURITY_POLL_MS);
        if (pin_ready[2] && previous_request != state.buzzer_on)
        {
            qosa_gpio_error_e result = qosa_gpio_set_level(pin_config[2].gpio_num, buzzer_level(state.buzzer_on));
            if (result == QOSA_GPIO_SUCCESS)
            {
                previous_request = state.buzzer_on;
            }
            else if (log_elapsed >= SECURITY_LOG_MS)
            {
                QLOGE("[SEC] Buzzer PIN%u write failed ret=%d", SECURITY_BUZZER_PIN, (int)result);
            }
        }
        if (last_mode != (int)state.mode || last_door_raw != (int)door_raw || last_ir_raw != (int)ir_raw ||
            last_door_valid != door_valid || last_ir_valid != ir_valid || log_elapsed >= SECURITY_LOG_MS)
        {
            QLOGI("[SEC] DoorValid=%d DoorRaw=%d DoorOpen=%d IRValid=%d IRRaw=%d Approach=%d Mode=%s Beep=%d BuzzerReady=%d",
                  door_valid, (int)door_raw, state.door.valid ? state.door.active : -1,
                  ir_valid, (int)ir_raw, state.ir.valid ? state.ir.active : -1,
                  names[state.mode], state.buzzer_on, pin_ready[2]);
            last_mode = (int)state.mode;
            last_door_raw = (int)door_raw;
            last_ir_raw = (int)ir_raw;
            last_door_valid = door_valid;
            last_ir_valid = ir_valid;
            log_elapsed = 0U;
        }
        qosa_task_sleep_ms(SECURITY_POLL_MS);
        log_elapsed += SECURITY_POLL_MS;
    }
}

void security_demo_init(void)
{
    int result;
    if (security_task_handle != QOSA_NULL)
    {
        return;
    }
    result = qosa_task_create(&security_task_handle, 4096U, QOSA_PRIORITY_NORMAL,
                              "security_alarm", security_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        security_task_handle = QOSA_NULL;
        QLOGE("[SEC] Task create failed: %d", result);
    }
}

UNIRTOS_APP_EXPORT(700, "security_alarm", security_demo_init);