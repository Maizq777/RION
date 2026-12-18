#ifndef RION_PUSHER_H
#define RION_PUSHER_H

#include <stdint.h>

void pusher_init(uint32_t now);
void pusher_loop(uint32_t now);

#endif /* RION_PUSHER_H */
