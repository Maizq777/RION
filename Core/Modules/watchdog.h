#ifndef RION_WATCHDOG_H
#define RION_WATCHDOG_H

#include <stdint.h>
#include <stdbool.h>

void watchdog_init(uint32_t now);
void watchdog_alive(uint32_t now);
bool watchdog_check(uint32_t now);

uint32_t watchdog_now(void);
uint8_t watchdog_take_reset_flags(void);

#endif /* RION_WATCHDOG_H */
