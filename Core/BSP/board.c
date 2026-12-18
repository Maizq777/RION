#include "board.h"
#include "can_bus.h"
#include "config.h"
#include "main.h"

static volatile bool blocked = true;
static volatile uint16_t events;

static uint32_t lock(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static void unlock(uint32_t primask)
{
    __set_PRIMASK(primask);
}

static void outputs_off(void)
{
    const uint32_t drive_pins = (uint32_t)(GPIO_PIN_1 | GPIO_PIN_2);

    GPIOA->BSRR = drive_pins << 16;
    GPIOB->BSRR = (uint32_t)GPIO_PIN_6 << 16;
}

void board_off(void)
{
    uint32_t primask = lock();

    blocked = true;
    outputs_off();

    unlock(primask);
}

bool board_drive(Dir dir)
{
    const uint32_t drive_pins = (uint32_t)(GPIO_PIN_1 | GPIO_PIN_2);
    uint32_t primask = lock();
    uint32_t set = 0U;
    bool valid = true;
    bool ok;

    if (dir == DIR_EXTEND)
    {
        set = (uint32_t)GPIO_PIN_1;
    }
    else if (dir == DIR_RETRACT)
    {
        set = (uint32_t)GPIO_PIN_2;
    }
    else if (dir != DIR_STOP)
    {
        valid = false;
    }

    if (blocked || !valid)
    {
        set = 0U;
    }

    GPIOA->BSRR = set | ((drive_pins & ~set) << 16);
    ok = valid && !blocked && (dir == DIR_STOP || set != 0U);

    unlock(primask);
    return ok;
}

bool board_allow(bool node_ok)
{
    uint32_t primask = lock();
    bool outputs_safe;
    bool can_ok;
    bool ok;

    outputs_safe = ((GPIOA->ODR & (uint32_t)(GPIO_PIN_1 | GPIO_PIN_2)) == 0U) &&
                   ((GPIOB->ODR & (uint32_t)GPIO_PIN_6) == 0U);
    can_ok = !can_bus_is_bus_off() &&
             !can_bus_is_recovering() &&
             !can_bus_recovery_failed();
    ok = node_ok && (events == 0U) && can_ok && outputs_safe;

    if (ok)
    {
        blocked = false;
    }
    else
    {
        blocked = true;
        outputs_off();
    }

    unlock(primask);
    return ok;
}

void board_fault(uint16_t bits)
{
    uint32_t primask = lock();

    blocked = true;
    outputs_off();
    events |= bits;

    unlock(primask);
}

uint16_t board_take_events(void)
{
    uint32_t primask = lock();
    uint16_t value = events;

    events = 0U;
    unlock(primask);
    return value;
}

bool board_events_pending(void)
{
    uint32_t primask = lock();
    bool pending = (events != 0U);

    unlock(primask);
    return pending;
}

uint32_t board_now(void)
{
    return HAL_GetTick();
}

uint8_t board_take_reset_flags(void)
{
    uint32_t csr = RCC->CSR;
    uint8_t flags = 0U;

    if ((csr & RCC_CSR_PORRSTF) != 0U)
    {
        flags |= RESET_REASON_POR;
    }
    if ((csr & RCC_CSR_PINRSTF) != 0U)
    {
        flags |= RESET_REASON_PIN;
    }
    if ((csr & RCC_CSR_SFTRSTF) != 0U)
    {
        flags |= RESET_REASON_SW;
    }
    if ((csr & RCC_CSR_IWDGRSTF) != 0U)
    {
        flags |= RESET_REASON_IWDG;
    }
    if ((csr & RCC_CSR_WWDGRSTF) != 0U)
    {
        flags |= RESET_REASON_WWDG;
    }
    if ((csr & RCC_CSR_LPWRRSTF) != 0U)
    {
        flags |= RESET_REASON_LPWR;
    }

    RCC->CSR |= RCC_CSR_RMVF;
    return flags;
}
