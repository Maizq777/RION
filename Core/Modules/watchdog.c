#include "watchdog.h"
#include "board.h"
#include "iwdg.h"
#include "config.h"

static uint32_t last_alive_ms;
static uint32_t window_start_ms;
static volatile uint32_t alive_count;
static bool failed;

void watchdog_init(uint32_t now)
{
    last_alive_ms = now;
    window_start_ms = now;
    alive_count = 0U;
    failed = false;
}

void watchdog_alive(uint32_t now)
{
    if ((uint32_t)(now - last_alive_ms) > WATCHDOG_GAP_MS)
    {
        failed = true;
    }
    last_alive_ms = now;
    alive_count++;
}

bool watchdog_check(uint32_t now)
{
    uint32_t window = (uint32_t)(now - window_start_ms);

    if (window < WATCHDOG_WINDOW_MS)
    {
        return !failed;
    }

    if (window > WATCHDOG_WINDOW_MAX_MS ||
        alive_count < WATCHDOG_MIN_ALIVE ||
        (uint32_t)(now - last_alive_ms) > WATCHDOG_GAP_MS)
    {
        failed = true;
    }

    window_start_ms = now;
    alive_count = 0U;

    if (failed)
    {
        board_off();
        return false;
    }
    if (!bsp_iwdg_refresh())
    {
        failed = true;
        board_off();
        return false;
    }
    return true;
}

uint32_t watchdog_now(void)
{
    return board_now();
}

uint8_t watchdog_take_reset_flags(void)
{
    return board_take_reset_flags();
}
