#ifndef RION_BOARD_H
#define RION_BOARD_H

#include <stdint.h>
#include <stdbool.h>

/* PA1/PA2 software direction convention, see manual chapter 5. */
typedef enum
{
    DIR_STOP = 0,
    DIR_EXTEND = 1,
    DIR_RETRACT = 2
} Dir;

/* Shutdown/fault events shared between ISR paths and the main loop. */
#define BOARD_EVT_DISABLE       (1U << 0)
#define BOARD_EVT_ESTOP         (1U << 1)
#define BOARD_EVT_RX_OVERFLOW   (1U << 2)
#define BOARD_EVT_BUS_OFF       (1U << 3)

void board_off(void);
bool board_drive(Dir dir);
bool board_allow(bool node_ok);
void board_fault(uint16_t events);
uint16_t board_take_events(void);
bool board_events_pending(void);

uint32_t board_now(void);
uint8_t board_take_reset_flags(void);

#endif /* RION_BOARD_H */
