#ifndef RION_PROTOCOL_H
#define RION_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>
#include "config.h"

#define PROTOCOL_MAJOR          1U
#define PROTOCOL_MINOR          0U

typedef enum
{
    OP_DISABLE = 0,
    OP_ARM = 1,
    OP_ENABLE = 2,
    OP_RUN = 3,
    OP_CLEAR = 4,
    OP_ESTOP = 5
} Op;

typedef struct
{
    Op op;
    uint8_t dir;
    uint8_t seq;
    uint32_t session;
} Cmd;

/* Fault bits, manual chapter 8. */
#define FAULT_CAN_TIMEOUT       (1U << 0)
#define FAULT_BUS_OFF           (1U << 1)
#define FAULT_RX_OVERFLOW       (1U << 2)
#define FAULT_TASK_OVERRUN      (1U << 3)
#define FAULT_ACT_TIMEOUT       (1U << 4)
#define FAULT_CONFIG_ERROR      (1U << 6)
#define FAULT_IWDG_RESET        (1U << 8)
#define FAULT_CPU_EXCEPTION     (1U << 9)
#define FAULT_ESTOP             (1U << 10)

uint8_t protocol_crc8(const uint8_t *data, uint8_t length);
uint8_t protocol_frame_crc(uint16_t id, const uint8_t bytes[8]);
bool cmd_decode(uint16_t id, const uint8_t bytes[8], Cmd *cmd);

void protocol_make_status(uint8_t bytes[8], uint8_t node_state,
                          uint8_t motor_state, uint8_t seq, uint32_t session);
void protocol_make_heartbeat(uint8_t bytes[8], uint8_t node_state, uint32_t uptime_s);
void protocol_make_fault(uint8_t bytes[8], uint16_t current_faults,
                         uint16_t latched_faults, uint8_t reset_reason,
                         uint8_t previous_state, uint8_t event_count);

#endif /* RION_PROTOCOL_H */
