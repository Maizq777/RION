#ifndef RION_CAN_BUS_H
#define RION_CAN_BUS_H

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint16_t id;
    uint8_t data[8];
    uint32_t rx_ms;
} CanFrame;

typedef enum
{
    CAN_BUS_RX_OK = 0,
    CAN_BUS_RX_INVALID,
    CAN_BUS_RX_ERROR
} CanBusRxResult;

bool can_bus_init(uint8_t node_id);
bool can_bus_read(CanFrame *frame);
bool can_bus_send(const CanFrame *frame);
void can_bus_flush(void);

CanBusRxResult can_bus_hw_receive(CanFrame *frame);
bool can_bus_rx_push(const CanFrame *frame);

void can_bus_recover(uint32_t now);
bool can_bus_is_bus_off(void);
bool can_bus_is_recovering(void);
bool can_bus_recovery_failed(void);
bool can_bus_is_normal(void);

uint32_t can_bus_error_code(void);
void can_bus_clear_error(void);

#endif /* RION_CAN_BUS_H */
