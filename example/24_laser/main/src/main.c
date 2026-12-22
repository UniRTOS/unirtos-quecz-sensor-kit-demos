#include "laser_config.h"
#include "laser_interlock.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_dev_eigen.h"
#include "qosa_sys.h"
#include "qosa_log.h"
#include "unirtos_app_init_registry.h"

#define QOS_LOG_TAG LOG_TAG_DEMO
#define LASER_PIN_COUNT 3U

static qosa_task_t laser_task_handle = QOSA_NULL;
static qosa_pin_cfg_t pin_config[LASER_PIN_COUNT];
static int pin_ready[LASER_PIN_COUNT];
static int output_fault;
static const qosa_uint8_t physical_pins[LASER_PIN_COUNT] = {
    LASER_OUTPUT_PIN, LASER_TOUCH_PIN, LASER_OBSTACLE_PIN
};

static qosa_gpio_level_e laser_level(int on)
{
    return ((on != 0) == (LASER_ACTIVE_HIGH != 0)) ? QOSA_GPIO_LEVEL_HIGH : QOSA_GPIO_LEVEL_LOW;
}

static int setup_hardware(void)
{
    unsigned int index;
    unsigned int previous;
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[LASER] GPIO voltage setup failed; do not enable laser supply");
        return 0;
    }
    for (index = 0U; index < LASER_PIN_COUNT; ++index)
    {
        int conflict = 0;
        if (qosa_get_pin_default_cfg(physical_pins[index], &pin_config[index]) != QOSA_GPIO_SUCCESS ||
            pin_config[index].gpio_num >= QOSA_GPIO_MAX)
        {
            QLOGE("[LASER] PIN%u mapping failed", (unsigned int)physical_pins[index]);
            if (index == 2U)
            {
                continue;
            }
            return 0;
        }
        for (previous = 0U; previous < index; ++previous)
        {
            if (physical_pins[index] == physical_pins[previous] ||
                pin_config[index].gpio_num == pin_config[previous].gpio_num)
            {
                conflict = 1;
            }
        }
        if (conflict ||
            qosa_pin_set_func(physical_pins[index], pin_config[index].gpio_func) != QOSA_PINCTRL_SUCCESS ||
            qosa_gpio_init(pin_config[index].gpio_num,
                          index == 0U ? QOSA_GPIO_DIRECTION_OUTPUT : QOSA_GPIO_DIRECTION_INPUT,
                          index == 0U ? QOSA_GPIO_PULL_NONE :
                          (index == 1U ? LASER_TOUCH_PULL : QOSA_GPIO_PULL_UP),
                          index == 0U ? laser_level(0) : QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
        {
            QLOGE("[LASER] PIN%u init/conflict failed", (unsigned int)physical_pins[index]);
            if (index == 2U)
            {
                continue;
            }
            return 0;
        }
        pin_ready[index] = 1;
        QLOGI("[LASER] PIN%u -> GPIO%d ready", (unsigned int)physical_pins[index],
              (int)pin_config[index].gpio_num);
    }
    return 1;
}

static int write_laser(int on)
{
    if (!pin_ready[0])
    {
        return 0;
    }
    if (qosa_gpio_set_level(pin_config[0].gpio_num, laser_level(on)) != QOSA_GPIO_SUCCESS)
    {
        if (!output_fault)
        {
            QLOGE("[LASER] Output write failed; OFF not guaranteed, lockout until reboot");
        }
        output_fault = 1;
        (void)qosa_gpio_set_level(pin_config[0].gpio_num, laser_level(0));
        return 0;
    }
    return 1;
}

static void laser_task(void *context)
{
    laser_interlock_t state;
    unsigned int log_elapsed = LASER_LOG_MS;
    int last_touch = -1;
    int last_obstacle = -1;
    int last_valid = -1;
    int last_on = -1;
    int last_fault = -1;
    int last_armed = -1;
    unsigned int touch_edges = 0U;
    unsigned int obstacle_edges = 0U;
    (void)context;
    if (!setup_hardware())
    {
        (void)write_laser(0);
        QLOGE("[LASER] Startup blocked; disconnect laser power and fix initialization");
        return;
    }
    laser_interlock_reset(&state);
    QLOGI("[LASER] TOUCH ONLY, obstacle protection DISABLED: touch_active_high=%d output_active_high=%d",
          LASER_TOUCH_ACTIVE_HIGH, LASER_ACTIVE_HIGH);
        QLOGI("[LASER] Touch PIN%u pull=%d: verify released/held levels; constant active input cannot arm",
            LASER_TOUCH_PIN, (int)LASER_TOUCH_PULL);
    QLOGI("[LASER] Release first; OFF has no debounce; poll=%ums, not a safety-rated interlock", LASER_POLL_MS);
    for (;;)
    {
        qosa_gpio_level_e touch_raw = QOSA_GPIO_LEVEL_HIGH;
        qosa_gpio_level_e obstacle_raw = QOSA_GPIO_LEVEL_LOW;
        int touch_valid = qosa_gpio_get_level(pin_config[1].gpio_num, &touch_raw) == QOSA_GPIO_SUCCESS;
        int obstacle_valid = pin_ready[2] && qosa_gpio_get_level(pin_config[2].gpio_num, &obstacle_raw) == QOSA_GPIO_SUCCESS;
        int touched = (touch_raw == QOSA_GPIO_LEVEL_HIGH) == (LASER_TOUCH_ACTIVE_HIGH != 0);
        int obstacle = obstacle_raw == QOSA_GPIO_LEVEL_LOW;
        int valid = touch_valid && !output_fault;
        int write_ok;
        const char *reason;
        laser_interlock_update(&state, valid, touched, obstacle, LASER_POLL_MS);
        write_ok = write_laser(state.laser_on);
        if (!write_ok)
        {
            laser_interlock_reset(&state);
        }
        if (last_touch >= 0 && last_touch != (int)touch_raw)
        {
            ++touch_edges;
        }
        if (last_obstacle >= 0 && last_obstacle != (int)obstacle_raw)
        {
            ++obstacle_edges;
        }
        reason = output_fault ? "OUTPUT_LOCKOUT" :
                 !touch_valid ? "TOUCH_READ_ERROR" :
                 !state.armed ? "RELEASE_60MS" :
                 !touched ? "WAIT_TOUCH" :
                 !state.laser_on ? "QUALIFY_TOUCH_60MS" : "ON";
        if (last_valid != valid || last_on != state.laser_on || last_fault != output_fault ||
            log_elapsed >= LASER_LOG_MS)
        {
            QLOGI("[LASER] TouchValid=%d TouchRaw=%d Touched=%d IRValid=%d IRRaw=%d Blocked=%d Armed=%d RequestOn=%d WriteOK=%d Lockout=%d",
                  touch_valid, (int)touch_raw, touched, obstacle_valid, (int)obstacle_raw, obstacle,
                  state.armed, state.laser_on, write_ok, output_fault);
            QLOGI("[LASER] Reason=%s ClearMs=%u ReleaseMs=%u TouchMs=%u TouchEdges=%u IREdges=%u",
                  reason, state.clear_ms, state.release_ms, state.touch_ms, touch_edges, obstacle_edges);
            if (log_elapsed >= LASER_LOG_MS && obstacle_edges > 10U)
            {
                QLOGI("[LASER] IR unstable; diagnostic only, obstacle protection DISABLED");
            }
            touch_edges = 0U;
            obstacle_edges = 0U;
            log_elapsed = 0U;
        }
        if (last_armed != state.armed && state.armed)
        {
            QLOGI("[LASER] Armed: release qualified; waiting for held touch on PIN%u",
                  LASER_TOUCH_PIN);
        }
        last_touch = (int)touch_raw;
        last_obstacle = (int)obstacle_raw;
        last_valid = valid;
        last_on = state.laser_on;
        last_fault = output_fault;
        last_armed = state.armed;
        qosa_task_sleep_ms(LASER_POLL_MS);
        log_elapsed += LASER_POLL_MS;
    }
}

void laser_demo_init(void)
{
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS)
    {
        QLOGE("[LASER] GPIO voltage setup failed; do not enable laser supply");
    }
    int result;
    if (laser_task_handle != QOSA_NULL)
    {
        return;
    }
    result = qosa_task_create(&laser_task_handle, 4096U, QOSA_PRIORITY_NORMAL,
                              "laser_interlock", laser_task, QOSA_NULL);
    if (result != QOSA_ERROR_OK)
    {
        laser_task_handle = QOSA_NULL;
        QLOGE("[LASER] Task creation failed: %d; hardware OFF bias is required", result);
    }
}

UNIRTOS_APP_EXPORT(700, "laser_interlock", laser_demo_init);