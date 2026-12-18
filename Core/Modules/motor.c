#include "motor.h"
#include "config.h"

void motor_init(Motor *motor, uint32_t now)
{
    motor->state = MOTOR_INHIBITED;
    motor->dir = DIR_STOP;
    motor->start_ms = now;
    board_off();
}

bool motor_trigger(Motor *motor, Dir dir, uint32_t now)
{
    if (dir != DIR_EXTEND && dir != DIR_RETRACT)
    {
        return false;
    }

    if (motor->state == MOTOR_EXTENDING || motor->state == MOTOR_RETRACTING)
    {
        return false;
    }

    if (!board_drive(dir))
    {
        motor->state = MOTOR_INHIBITED;
        motor->dir = DIR_STOP;
        return false;
    }

    motor->dir = dir;
    motor->start_ms = now;
    motor->state = (dir == DIR_EXTEND) ? MOTOR_EXTENDING : MOTOR_RETRACTING;
    return true;
}

void motor_update(Motor *motor, uint32_t now)
{
    if (motor->state != MOTOR_EXTENDING && motor->state != MOTOR_RETRACTING)
    {
        return;
    }

    if ((uint32_t)(now - motor->start_ms) >= PULSE_MS)
    {
        (void)board_drive(DIR_STOP);
        motor->dir = DIR_STOP;
        motor->state = MOTOR_STOPPED;
    }
}

void motor_stop(Motor *motor, uint32_t now)
{
    (void)now;
    (void)board_drive(DIR_STOP);
    motor->dir = DIR_STOP;
    motor->state = MOTOR_STOPPED;
}

void motor_abort(Motor *motor, uint32_t now)
{
    (void)now;
    board_off();
    motor->dir = DIR_STOP;
    motor->state = MOTOR_INHIBITED;
}

bool motor_allow(Motor *motor, bool node_ok)
{
    if (motor->state == MOTOR_EXTENDING || motor->state == MOTOR_RETRACTING)
    {
        return false;
    }
    return board_allow(node_ok);
}
