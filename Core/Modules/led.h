#ifndef RION_LED_H
#define RION_LED_H

#include <stdint.h>
#include <stdbool.h>

typedef enum
{
    LED_SYS = 0,
    LED_CAN = 1
} LedId;

void led_set(LedId id, bool on);
void led_blink(LedId id, uint32_t now, uint32_t period);

#endif /* RION_LED_H */
