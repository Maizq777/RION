#include "pusher.h"
#include "can_comm.h"
#include "config.h"
#include "led.h"
#include "motor.h"
#include "protocol.h"
#include "watchdog.h"

typedef enum
{
    NODE_INIT = 0,
    NODE_READY = 1,
    NODE_PULSE = 3,
    NODE_FAULT = 4,
    NODE_ESTOP = 5
} NodeState;

typedef struct
{
    NodeState state;
    uint32_t led_rx;
    uint16_t faults;
    uint16_t latched;
    bool rx_seen;
    bool can_ready;
    uint8_t event_count;
    uint8_t reset_reason;
    uint8_t previous_state;
    uint32_t start_ms;
} NodeContext;

static NodeContext node;
static Motor motor;
static uint32_t t1_ms;
static uint32_t t10_ms;
static uint32_t t100_ms;

static bool due(uint32_t now, uint32_t *last, uint32_t period)
{
    if ((uint32_t)(now - *last) < period)
    {
        return false;
    }
    *last = now;
    return true;
}

static bool config_valid(void)
{
    return node.can_ready && (PULSE_MS > 0U);
}

static void mark_rx_activity(uint32_t now)
{
    node.rx_seen = true;
    node.led_rx = now;
}

static void latch_fault_bits(uint16_t bits)
{
    uint16_t added = (uint16_t)(bits & (uint16_t)~node.latched);

    node.latched |= bits;
    if (added != 0U)
    {
        node.event_count++;
    }
}

static void send_fault_frame(void)
{
    (void)can_comm_send_fault(node.faults, node.latched, node.reset_reason,
                              node.previous_state, node.event_count);
}

static void app_trip(uint16_t bits, uint32_t now)
{
    if ((node.state != NODE_FAULT) && (node.state != NODE_ESTOP))
    {
        node.previous_state = (uint8_t)node.state;
    }

    node.faults |= bits;
    latch_fault_bits(bits);

    if ((bits & FAULT_ESTOP) != 0U)
    {
        node.state = NODE_ESTOP;
    }
    else if (node.state != NODE_ESTOP)
    {
        node.state = NODE_FAULT;
    }

    motor_abort(&motor, now);
    can_comm_flush();
    send_fault_frame();
}

/* 停止当前输出，并回到 READY。 */
static void app_stop_and_ready(uint32_t now)
{
    motor_stop(&motor, now);
    node.state = NODE_READY;
    (void)motor_allow(&motor, true);
    can_comm_flush();
}

/* 返回 true 表示处理了关断/故障事件，调用者不应再处理当前帧。 */
static bool app_check_fault(uint32_t now)
{
    uint16_t events = can_comm_take_events();
    uint16_t fault_bits = 0U;

    if (events == 0U)
    {
        return false;
    }

    if ((events & CAN_COMM_EVT_RX_OVERFLOW) != 0U)
    {
        fault_bits |= FAULT_RX_OVERFLOW;
    }
    if ((events & CAN_COMM_EVT_BUS_OFF) != 0U)
    {
        fault_bits |= FAULT_BUS_OFF;
    }
    if ((events & CAN_COMM_EVT_ESTOP) != 0U)
    {
        fault_bits |= FAULT_ESTOP;
        mark_rx_activity(now);
    }

    if (fault_bits != 0U)
    {
        app_trip(fault_bits, now);
    }

    if ((events & CAN_COMM_EVT_DISABLE) != 0U &&
        node.state != NODE_FAULT && node.state != NODE_ESTOP)
    {
        mark_rx_activity(now);
        app_stop_and_ready(now);
    }

    return true;
}

static bool app_clear_allowed(void)
{
    if ((node.latched & FAULT_TASK_OVERRUN) != 0U)
    {
        return false;
    }
    if (!config_valid() || !can_comm_link_ok() || can_comm_events_pending())
    {
        return false;
    }
    if (motor.state == MOTOR_EXTENDING || motor.state == MOTOR_RETRACTING)
    {
        return false;
    }
    return true;
}

static void app_command(const Cmd *cmd, uint32_t now)
{
    switch (cmd->op)
    {
    case OP_ESTOP:
        mark_rx_activity(now);
        app_trip(FAULT_ESTOP, now);
        break;

    case OP_DISABLE:
        if (node.state != NODE_FAULT && node.state != NODE_ESTOP)
        {
            mark_rx_activity(now);
            app_stop_and_ready(now);
        }
        break;

    case OP_CLEAR:
        if ((node.state == NODE_FAULT || node.state == NODE_ESTOP) &&
            app_clear_allowed())
        {
            motor_abort(&motor, now);
            if (motor_allow(&motor, true))
            {
                mark_rx_activity(now);
                node.faults = 0U;
                node.latched = 0U;
                node.state = NODE_READY;
                can_comm_flush();
            }
        }
        break;

    case OP_RUN:
        if (cmd->dir == 0U)
        {
            if (node.state != NODE_FAULT && node.state != NODE_ESTOP)
            {
                mark_rx_activity(now);
                app_stop_and_ready(now);
            }
        }
        else if (cmd->dir == 1U || cmd->dir == 2U)
        {
            if (node.state != NODE_READY)
            {
                break;
            }
            if (!config_valid() || !can_comm_link_ok() || can_comm_events_pending())
            {
                break;
            }

            if (motor_allow(&motor, true) &&
                motor_trigger(&motor, (Dir)cmd->dir, now))
            {
                mark_rx_activity(now);
                node.state = NODE_PULSE;
            }
            else if (!can_comm_events_pending())
            {
                app_trip(FAULT_CONFIG_ERROR, now);
            }
        }
        break;

    case OP_ARM:
    case OP_ENABLE:
    default:
        break;
    }
}

static void led_task(uint32_t now)
{
    if (node.state == NODE_INIT)
    {
        led_set(LED_SYS, true);
    }
    else
    {
        led_blink(LED_SYS, now,
                  (node.state == NODE_FAULT || node.state == NODE_ESTOP)
                      ? LED_FAST_PERIOD_MS
                      : LED_SLOW_PERIOD_MS);
    }

    if (can_comm_link_fault())
    {
        led_blink(LED_CAN, now, LED_FAST_PERIOD_MS);
    }
    else
    {
        led_set(LED_CAN, node.rx_seen &&
                         ((uint32_t)(now - node.led_rx) < LED_RX_HOLD_MS));
    }
}

static void app_task_10ms(uint32_t now)
{
    if ((node.faults & FAULT_BUS_OFF) != 0U && can_comm_link_ok())
    {
        node.faults = (uint16_t)(node.faults & (uint16_t)~FAULT_BUS_OFF);
    }

    led_task(now);

    (void)can_comm_send_status((uint8_t)node.state, (uint8_t)motor.state, 0U, 0U);

    uint32_t watchdog_ms = watchdog_now();
    if (!watchdog_check(watchdog_ms))
    {
        if ((node.latched & FAULT_TASK_OVERRUN) == 0U)
        {
            app_trip(FAULT_TASK_OVERRUN, watchdog_ms);
        }
    }
}

static void app_task_100ms(uint32_t now)
{
    uint32_t uptime_s = (uint32_t)((now - node.start_ms) / 1000U);

    if (node.latched != 0U)
    {
        send_fault_frame();
    }
    (void)can_comm_send_heartbeat((uint8_t)node.state, uptime_s);
}

void pusher_init(uint32_t now)
{
    uint8_t reset_flags;

    node.state = NODE_INIT;
    node.led_rx = 0U;
    node.faults = 0U;
    node.latched = 0U;
    node.rx_seen = false;
    node.can_ready = false;
    node.event_count = 0U;
    node.reset_reason = 0U;
    node.previous_state = (uint8_t)NODE_INIT;
    node.start_ms = now;

    t1_ms = now;
    t10_ms = now;
    t100_ms = now;

    motor_init(&motor, now);
    watchdog_init(now);

    reset_flags = watchdog_take_reset_flags();
    node.reset_reason = reset_flags;

    node.can_ready = can_comm_init(NODE_ID);
    can_comm_flush();

    if ((reset_flags & RESET_REASON_IWDG) != 0U)
    {
        node.latched |= FAULT_IWDG_RESET;
    }
    if (!config_valid())
    {
        node.latched |= FAULT_CONFIG_ERROR;
        node.faults |= FAULT_CONFIG_ERROR;
    }

    if (node.latched != 0U)
    {
        node.event_count++;
        node.state = NODE_FAULT;
        node.previous_state = (uint8_t)NODE_INIT;
    }
    else
    {
        node.state = NODE_READY;

        if (!motor_allow(&motor, true))
        {
            node.faults |= FAULT_CONFIG_ERROR;
            node.latched |= FAULT_CONFIG_ERROR;
            node.event_count++;
            node.previous_state = (uint8_t)NODE_READY;
            node.state = NODE_FAULT;
        }
        else if (POWER_ON_RETRACT != 0U)
        {
            if (motor_trigger(&motor, DIR_RETRACT, now))
            {
                node.state = NODE_PULSE;
            }
            else
            {
                node.faults |= FAULT_CONFIG_ERROR;
                node.latched |= FAULT_CONFIG_ERROR;
                node.event_count++;
                node.previous_state = (uint8_t)NODE_READY;
                node.state = NODE_FAULT;
            }
        }
    }

    led_set(LED_SYS, false);
    led_set(LED_CAN, false);
    if (node.latched != 0U)
    {
        send_fault_frame();
    }
}

void pusher_loop(uint32_t now)
{
    (void)app_check_fault(now);
    can_comm_recover(now);

    if (due(now, &t1_ms, 1U))
    {
        for (uint8_t i = 0U; i < RX_BUDGET; ++i)
        {
            Cmd cmd;
            uint32_t rx_ms = 0U;
            CanCommReadResult result;

            result = can_comm_read_command(&cmd, &rx_ms, &now);
            if (result == CAN_COMM_READ_EMPTY)
            {
                break;
            }

            if (app_check_fault(now))
            {
                break;
            }
            if (result == CAN_COMM_READ_INVALID)
            {
                continue;
            }
            if ((uint32_t)(now - rx_ms) > RX_MAX_AGE_MS)
            {
                continue;
            }

            app_command(&cmd, now);
        }

        (void)app_check_fault(now);

        motor_update(&motor, now);
        if (node.state == NODE_PULSE &&
            motor.state == MOTOR_STOPPED &&
            !can_comm_events_pending())
        {
            node.state = NODE_READY;
        }

        watchdog_alive(watchdog_now());
    }

    if (due(now, &t10_ms, 10U))
    {
        app_task_10ms(now);
    }
    if (due(now, &t100_ms, 100U))
    {
        app_task_100ms(now);
    }
}
