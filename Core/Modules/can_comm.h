#ifndef RION_CAN_COMM_H
#define RION_CAN_COMM_H

#include <stdint.h>
#include <stdbool.h>
#include "protocol.h"

typedef enum
{
    CAN_COMM_READ_EMPTY = 0,
    CAN_COMM_READ_OK,
    CAN_COMM_READ_INVALID
} CanCommReadResult;

#define CAN_COMM_EVT_DISABLE        (1U << 0)
#define CAN_COMM_EVT_ESTOP          (1U << 1)
#define CAN_COMM_EVT_RX_OVERFLOW    (1U << 2)
#define CAN_COMM_EVT_BUS_OFF        (1U << 3)

bool can_comm_init(uint8_t node_id);
CanCommReadResult can_comm_read_command(Cmd *cmd, uint32_t *rx_ms, uint32_t *now);
uint16_t can_comm_take_events(void);
bool can_comm_events_pending(void);
void can_comm_flush(void);
void can_comm_recover(uint32_t now);

bool can_comm_link_ok(void);
bool can_comm_link_fault(void);

bool can_comm_send_status(uint8_t node_state, uint8_t motor_state,
                          uint8_t seq, uint32_t session);
bool can_comm_send_heartbeat(uint8_t node_state, uint32_t uptime_s);
bool can_comm_send_fault(uint16_t current_faults, uint16_t latched_faults,
                         uint8_t reset_reason, uint8_t previous_state,
                         uint8_t event_count);

#endif /* RION_CAN_COMM_H */
