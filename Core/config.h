#ifndef RION_CONFIG_H
#define RION_CONFIG_H

#include <stdint.h>

/* Node and protocol identity. */
#define NODE_ID                 1U
#define CAN_ID_ESTOP            0x080U
#define CAN_ID_CMD              (0x100U + NODE_ID)
#define CAN_ID_FAULT            (0x180U + NODE_ID)
#define CAN_ID_STATUS           (0x200U + NODE_ID)
#define CAN_ID_HEARTBEAT        (0x700U + NODE_ID)

/* Base firmware timing and safety parameters. */
#define RX_MAX_AGE_MS           20U
#define RX_BUDGET               8U

/* One CAN direction frame triggers one output pulse of this length. */
#define PULSE_MS                1000U

/* 1: automatically retract once after power-on self-check passes. */
#define POWER_ON_RETRACT        1U

/* LED diagnostics (manual chapter 4). */
#define LED_SLOW_PERIOD_MS      1000U
#define LED_FAST_PERIOD_MS      250U
#define LED_RX_HOLD_MS          60U

/* CAN bus-off recovery (manual chapter 9). */
#define CAN_RECOVERY_WAIT_MS    500U
#define CAN_RECOVERY_TIMEOUT_MS 1000U
#define CAN_RECOVERY_ATTEMPTS   3U

/* Watchdog health supervision (manual chapter 9). */
#define WATCHDOG_GAP_MS         2U
#define WATCHDOG_WINDOW_MS      10U
#define WATCHDOG_WINDOW_MAX_MS  12U
#define WATCHDOG_MIN_ALIVE      8U

/* Reset reason bits (manual chapter 7, FAULT frame byte 4). */
#define RESET_REASON_POR        (1U << 0)
#define RESET_REASON_PIN        (1U << 1)
#define RESET_REASON_SW         (1U << 2)
#define RESET_REASON_IWDG       (1U << 3)
#define RESET_REASON_WWDG       (1U << 4)
#define RESET_REASON_LPWR       (1U << 5)

#endif /* RION_CONFIG_H */
