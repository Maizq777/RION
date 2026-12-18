#ifndef RION_MOTOR_H
#define RION_MOTOR_H

#include <stdint.h>
#include <stdbool.h>
#include "board.h"

typedef enum
{
    MOTOR_STOPPED = 0,      /* 停着，ready */
    MOTOR_EXTENDING = 1,    /* 正在输出伸出脉冲 */
    MOTOR_RETRACTING = 2,   /* 正在输出缩回脉冲 */
    MOTOR_INHIBITED = 4     /* 故障或未使能，输出禁止 */
} MotorState;

typedef struct
{
    MotorState state;
    Dir dir;
    uint32_t start_ms;
} Motor;

void motor_init(Motor *motor, uint32_t now);

/* 触发一次单方向脉冲；正在动作时返回 false，不重新计时。 */
bool motor_trigger(Motor *motor, Dir dir, uint32_t now);

/* 每 1ms 调用，脉冲到时间后自动两脚拉低并回到 STOPPED。 */
void motor_update(Motor *motor, uint32_t now);

/* 立即停止输出，但保留上层的允许状态。 */
void motor_stop(Motor *motor, uint32_t now);

/* 故障关闭：board_off，并进入 INHIBITED。 */
void motor_abort(Motor *motor, uint32_t now);

/* 清除 board 的 blocked 锁存，允许后续触发。 */
bool motor_allow(Motor *motor, bool node_ok);

#endif /* RION_MOTOR_H */
