#include "led.h"
#include "gpio.h"

typedef struct
{
    Gpio base;
} Led;

/* Both LEDs are active low: PA6 is SYS, PB1 is CAN. */
static const Led leds[2] = {
    {{GPIOA, GPIO_PIN_6, false}},
    {{GPIOB, GPIO_PIN_1, false}}
};

void led_set(LedId id, bool on)
{
    if ((unsigned)id >= 2U)
    {
        return;
    }
    gpio_set(&leds[id].base, on);
}

void led_blink(LedId id, uint32_t now, uint32_t period)
{
    if (period == 0U)
    {
        led_set(id, false);
        return;
    }
    led_set(id, (now % period) < (period / 2U));
}
