#include "can_comm.h"
#include "can_bus.h"
#include "board.h"
#include "config.h"
#include "can.h"

bool can_comm_init(uint8_t node_id)
{
    return can_bus_init(node_id);
}

CanCommReadResult can_comm_read_command(Cmd *cmd, uint32_t *rx_ms, uint32_t *now)
{
    CanFrame frame;

    if (!can_bus_read(&frame))
    {
        return CAN_COMM_READ_EMPTY;
    }
    if (now != 0)
    {
        *now = board_now();
    }
    if (rx_ms != 0)
    {
        *rx_ms = frame.rx_ms;
    }
    if (!cmd_decode(frame.id, frame.data, cmd))
    {
        return CAN_COMM_READ_INVALID;
    }
    return CAN_COMM_READ_OK;
}

uint16_t can_comm_take_events(void)
{
    uint16_t board_events = board_take_events();
    uint16_t result = 0U;

    if ((board_events & BOARD_EVT_DISABLE) != 0U)
    {
        result |= CAN_COMM_EVT_DISABLE;
    }
    if ((board_events & BOARD_EVT_ESTOP) != 0U)
    {
        result |= CAN_COMM_EVT_ESTOP;
    }
    if ((board_events & BOARD_EVT_RX_OVERFLOW) != 0U)
    {
        result |= CAN_COMM_EVT_RX_OVERFLOW;
    }
    if ((board_events & BOARD_EVT_BUS_OFF) != 0U)
    {
        result |= CAN_COMM_EVT_BUS_OFF;
    }
    return result;
}

bool can_comm_events_pending(void)
{
    return board_events_pending();
}

void can_comm_flush(void)
{
    can_bus_flush();
}

void can_comm_recover(uint32_t now)
{
    can_bus_recover(now);
}

bool can_comm_link_fault(void)
{
    return can_bus_is_bus_off() ||
           can_bus_is_recovering() ||
           can_bus_recovery_failed();
}

bool can_comm_link_ok(void)
{
    return !can_comm_link_fault() && can_bus_is_normal();
}

static bool can_comm_send_frame(uint16_t id, const uint8_t bytes[8])
{
    CanFrame frame;

    frame.id = id;
    for (uint8_t i = 0U; i < 8U; ++i)
    {
        frame.data[i] = bytes[i];
    }
    frame.rx_ms = 0U;
    return can_bus_send(&frame);
}

bool can_comm_send_status(uint8_t node_state, uint8_t motor_state,
                          uint8_t seq, uint32_t session)
{
    uint8_t bytes[8];

    protocol_make_status(bytes, node_state, motor_state, seq, session);
    return can_comm_send_frame(CAN_ID_STATUS, bytes);
}

bool can_comm_send_heartbeat(uint8_t node_state, uint32_t uptime_s)
{
    uint8_t bytes[8];

    protocol_make_heartbeat(bytes, node_state, uptime_s);
    return can_comm_send_frame(CAN_ID_HEARTBEAT, bytes);
}

bool can_comm_send_fault(uint16_t current_faults, uint16_t latched_faults,
                         uint8_t reset_reason, uint8_t previous_state,
                         uint8_t event_count)
{
    uint8_t bytes[8];

    protocol_make_fault(bytes, current_faults, latched_faults,
                        reset_reason, previous_state, event_count);
    return can_comm_send_frame(CAN_ID_FAULT, bytes);
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *handle)
{
    CanFrame frame;
    Cmd cmd;

    if (handle != &hcan || can_bus_is_recovering() || can_bus_recovery_failed())
    {
        return;
    }

    switch (can_bus_hw_receive(&frame))
    {
    case CAN_BUS_RX_OK:
        break;
    case CAN_BUS_RX_INVALID:
        return;
    case CAN_BUS_RX_ERROR:
    default:
        board_fault(BOARD_EVT_RX_OVERFLOW);
        return;
    }

    if (cmd_decode(frame.id, frame.data, &cmd) &&
        (cmd.op == OP_DISABLE || cmd.op == OP_ESTOP))
    {
        board_fault(cmd.op == OP_ESTOP ? BOARD_EVT_ESTOP : BOARD_EVT_DISABLE);
        return;
    }

    if (!can_bus_rx_push(&frame))
    {
        board_fault(BOARD_EVT_RX_OVERFLOW);
    }
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *handle)
{
    uint32_t error;

    if (handle != &hcan)
    {
        return;
    }

    error = can_bus_error_code();
    if ((error & HAL_CAN_ERROR_BOF) != 0U)
    {
        board_fault(BOARD_EVT_BUS_OFF);
    }
    if ((error & HAL_CAN_ERROR_RX_FOV0) != 0U)
    {
        board_fault(BOARD_EVT_RX_OVERFLOW);
    }
    can_bus_clear_error();
}
