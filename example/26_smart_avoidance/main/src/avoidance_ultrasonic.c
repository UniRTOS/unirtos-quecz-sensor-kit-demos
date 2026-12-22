#include "avoidance_ultrasonic.h"
#include "avoidance.h"
#include "avoidance_config.h"
#include "qosa_hw_timer.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

static qosa_hw_timer_t echo_timer;
static qosa_gpio_num_e trig_gpio;
static qosa_gpio_num_e echo_gpio;
static volatile int timer_expired;
static const char *failure_reason;
static int last_count;
static int first_count;
static int last_echo;
static unsigned int pulse_us;
static unsigned int report_count;
static const char *previous_reason;
static const char *last_status = "NOT_MEASURED";

const char *avoidance_ultrasonic_status(void)
{
    return last_status;
}

static void report_result(int valid)
{
    const char *reason = valid ? "OK" : failure_reason;
    last_status = reason;
    if (reason != previous_reason || ++report_count >= 10U)
    {
        QLOGI("[US] Result=%s Echo=%d ClockStart=%d ClockLast=%d Pulse=%uus Expired=%d",
              reason, last_echo, first_count, last_count, pulse_us, timer_expired);
        previous_reason = reason;
        report_count = 0U;
    }
}

static void timer_callback(void *context)
{
    (void)context;
    timer_expired = 1;
}

int avoidance_ultrasonic_init(qosa_gpio_num_e trig, qosa_gpio_num_e echo)
{
    qosa_hw_timer_cfg_t config;
    config.callback = timer_callback;
    config.param = QOSA_NULL;
    trig_gpio = trig;
    echo_gpio = echo;
    return qosa_hw_timer_create(&echo_timer, &config) == QOSA_ERROR_OK;
}

static int wait_elapsed(unsigned int duration_us)
{
    int start = qosa_hw_timer_get_count(echo_timer);
    unsigned int poll;
    first_count = start;
    if (start < 0)
    {
        return 0;
    }
    for (poll = 0U; poll < AVOID_MAX_POLLS && !timer_expired; ++poll)
    {
        int now = qosa_hw_timer_get_count(echo_timer);
        last_count = now;
        if (now < start)
        {
            failure_reason = "CLOCK_REVERSED_OR_ERROR";
            return 0;
        }
        if ((unsigned int)(now - start) >= duration_us)
        {
            return 1;
        }
    }
    failure_reason = timer_expired ? "TIMER_EXPIRED" : "CLOCK_NOT_ADVANCING_OR_POLL_LIMIT";
    return 0;
}

static int wait_echo(qosa_gpio_level_e expected, int *timestamp)
{
    int start = qosa_hw_timer_get_count(echo_timer);
    unsigned int poll;
    first_count = start;
    if (start < 0)
    {
        return 0;
    }
    for (poll = 0U; poll < AVOID_MAX_POLLS && !timer_expired; ++poll)
    {
        qosa_gpio_level_e level;
        int now;
        if (qosa_gpio_get_level(echo_gpio, &level) != QOSA_GPIO_SUCCESS)
        {
            failure_reason = "ECHO_READ_ERROR";
            return 0;
        }
        last_echo = (int)level;
        now = qosa_hw_timer_get_count(echo_timer);
        last_count = now;
        if (now < start || (unsigned int)(now - start) >= AVOID_ECHO_TIMEOUT_US)
        {
            failure_reason = now < start ? "CLOCK_REVERSED_OR_ERROR" :
                             (expected == QOSA_GPIO_LEVEL_HIGH ? "NO_ECHO_RISE" : "ECHO_HIGH_TIMEOUT");
            return 0;
        }
        if (level == expected)
        {
            *timestamp = now;
            return 1;
        }
    }
    failure_reason = timer_expired ? "TIMER_EXPIRED" : "CLOCK_NOT_ADVANCING_OR_POLL_LIMIT";
    return 0;
}

int avoidance_ultrasonic_read(unsigned int *distance_mm)
{
    qosa_gpio_level_e level;
    int rise = 0;
    int fall = 0;
    int valid = 0;
    failure_reason = "INVALID_ARGUMENT_OR_TIMER";
    first_count = -1;
    last_count = -1;
    last_echo = -1;
    pulse_us = 0U;
    timer_expired = 0;
    if (!distance_mm || !echo_timer)
    {
        report_result(0);
        return 0;
    }
    *distance_mm = 0U;
    if (qosa_gpio_get_level(echo_gpio, &level) != QOSA_GPIO_SUCCESS)
    {
        failure_reason = "ECHO_READ_ERROR";
        report_result(0);
        return 0;
    }
    last_echo = (int)level;
    if (level != QOSA_GPIO_LEVEL_LOW)
    {
        failure_reason = "ECHO_HIGH_BEFORE_TRIGGER";
        report_result(0);
        return 0;
    }
    if (qosa_hw_timer_start(echo_timer, AVOID_TIMER_PERIOD_US, QOSA_FALSE) != QOSA_ERROR_OK)
    {
        failure_reason = "TIMER_START_ERROR";
        report_result(0);
        return 0;
    }
    failure_reason = "TRIG_WRITE_OR_CLOCK_ERROR";
    if (qosa_gpio_set_level(trig_gpio, QOSA_GPIO_LEVEL_LOW) == QOSA_GPIO_SUCCESS &&
        wait_elapsed(2U) &&
        qosa_gpio_set_level(trig_gpio, QOSA_GPIO_LEVEL_HIGH) == QOSA_GPIO_SUCCESS &&
        wait_elapsed(12U) &&
        qosa_gpio_set_level(trig_gpio, QOSA_GPIO_LEVEL_LOW) == QOSA_GPIO_SUCCESS &&
        wait_echo(QOSA_GPIO_LEVEL_HIGH, &rise) &&
        wait_echo(QOSA_GPIO_LEVEL_LOW, &fall) && fall >= rise)
    {
        pulse_us = (unsigned int)(fall - rise);
        valid = avoidance_echo_mm(pulse_us, distance_mm);
        failure_reason = "PULSE_OUT_OF_RANGE";
    }
    if (qosa_gpio_set_level(trig_gpio, QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS)
    {
        failure_reason = "TRIG_LOW_CLEANUP_ERROR";
        valid = 0;
    }
    if (qosa_hw_timer_stop(echo_timer) != QOSA_ERROR_OK)
    {
        failure_reason = "TIMER_STOP_ERROR";
        valid = 0;
    }
    report_result(valid);
    return valid;
}