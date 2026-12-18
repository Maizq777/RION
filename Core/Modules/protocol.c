#include "protocol.h"

static uint32_t read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static void write_u32(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
    bytes[2] = (uint8_t)(value >> 16);
    bytes[3] = (uint8_t)(value >> 24);
}

static void write_u16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

uint8_t protocol_crc8(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0xFFU;

    while (length-- != 0U)
    {
        crc ^= *data++;
        for (uint8_t i = 0U; i < 8U; ++i)
        {
            crc = (uint8_t)((crc & 0x80U) ? (uint8_t)((crc << 1) ^ 0x1DU)
                                         : (uint8_t)(crc << 1));
        }
    }
    return (uint8_t)(crc ^ 0xFFU);
}

uint8_t protocol_frame_crc(uint16_t id, const uint8_t bytes[8])
{
    uint8_t data[9];

    data[0] = (uint8_t)id;
    data[1] = (uint8_t)(id >> 8);
    for (uint8_t i = 0U; i < 7U; ++i)
    {
        data[i + 2U] = bytes[i];
    }
    return protocol_crc8(data, (uint8_t)sizeof(data));
}

bool cmd_decode(uint16_t id, const uint8_t bytes[8], Cmd *cmd)
{
    uint32_t session;

    if ((id != CAN_ID_CMD && id != CAN_ID_ESTOP) ||
        (protocol_frame_crc(id, bytes) != bytes[7]) ||
        bytes[0] > (uint8_t)OP_ESTOP)
    {
        return false;
    }

    if (id == CAN_ID_ESTOP)
    {
        if (bytes[0] != (uint8_t)OP_ESTOP)
        {
            return false;
        }
        for (uint8_t i = 1U; i < 7U; ++i)
        {
            if (bytes[i] != 0U)
            {
                return false;
            }
        }
    }

    if (bytes[1] > 2U || (bytes[0] != (uint8_t)OP_RUN && bytes[1] != 0U))
    {
        return false;
    }

    session = read_u32(&bytes[3]);
    if (bytes[0] >= (uint8_t)OP_ARM && bytes[0] <= (uint8_t)OP_RUN && session == 0U)
    {
        return false;
    }
    if (bytes[0] == (uint8_t)OP_CLEAR && session != 0U)
    {
        return false;
    }

    cmd->op = (Op)bytes[0];
    cmd->dir = bytes[1];
    cmd->seq = bytes[2];
    cmd->session = session;
    return true;
}

void protocol_make_status(uint8_t bytes[8], uint8_t node_state,
                          uint8_t motor_state, uint8_t seq, uint32_t session)
{
    bytes[0] = node_state;
    bytes[1] = (uint8_t)((motor_state & 0x0FU) | 0x20U);
    bytes[2] = seq;
    write_u32(&bytes[3], session);
    bytes[7] = protocol_frame_crc(CAN_ID_STATUS, bytes);
}

void protocol_make_heartbeat(uint8_t bytes[8], uint8_t node_state, uint32_t uptime_s)
{
    bytes[0] = node_state;
    bytes[1] = PROTOCOL_MAJOR;
    bytes[2] = PROTOCOL_MINOR;
    write_u32(&bytes[3], uptime_s);
    bytes[7] = protocol_frame_crc(CAN_ID_HEARTBEAT, bytes);
}

void protocol_make_fault(uint8_t bytes[8], uint16_t current_faults,
                         uint16_t latched_faults, uint8_t reset_reason,
                         uint8_t previous_state, uint8_t event_count)
{
    write_u16(&bytes[0], current_faults);
    write_u16(&bytes[2], latched_faults);
    bytes[4] = reset_reason;
    bytes[5] = previous_state;
    bytes[6] = event_count;
    bytes[7] = protocol_frame_crc(CAN_ID_FAULT, bytes);
}
