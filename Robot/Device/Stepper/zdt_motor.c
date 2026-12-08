/**
 * @file zdt_motor.c
 * @brief ZDT 步进电机单机控制与事件更新实现。
 */
#include "zdt_motor.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

static bool ZdtMotorReady(const ZDT_Motor_t *motor)
{
    return (motor != NULL) && motor->initialized &&
           (motor->bus != NULL) && motor->bus->initialized;
}

static ZDT_Result_e ZdtMotorSend(ZDT_Motor_t *motor, const ZDT_Frame_t *frame)
{
    return ZdtMotorReady(motor)
        ? ZDTBus_SendFrame(motor->bus, frame)
        : ZDT_ERROR_NOT_INITIALIZED;
}

static ZDT_Result_e ZdtMotorPositionCmd(ZDT_Motor_t *motor, int32_t position,
    uint16_t rpm, uint16_t accel, uint16_t decel, bool absolute, bool sync)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    if (motor->invert_direction) {
        if (position == INT32_MIN) {
            return ZDT_ERROR_ARGUMENT;
        }
        position = -position;
    }

    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildPosition(
        motor->address, position, rpm, accel, decel, absolute, sync, &frame);
    if (res != ZDT_OK) {
        return res;
    }
    res = ZdtMotorSend(motor, &frame);
    if ((res == ZDT_OK) || (res == ZDT_PENDING)) {
        motor->status.position_reached = false;
    }
    return res;
}

ZDT_Result_e ZDTMotor_Register(
    ZDT_Motor_t *motor, ZDT_Bus_t *bus, const ZDT_MotorConfig_t *config)
{
    if ((motor == NULL) || (bus == NULL) || (config == NULL) ||
        !bus->initialized || (config->address == ZDT_BROADCAST_ADDRESS)) {
        return ZDT_ERROR_ARGUMENT;
    }

    memset(motor, 0, sizeof(*motor));
    motor->bus = bus;
    motor->address = config->address;
    motor->invert_direction = config->invert_direction;
    ZDT_Result_e res = ZDTBus_AttachMotor(bus, motor);
    if (res != ZDT_OK) {
        memset(motor, 0, sizeof(*motor));
        return res;
    }
    motor->initialized = true;
    return ZDT_OK;
}

ZDT_Result_e ZDTMotor_Enable(ZDT_Motor_t *motor, bool enable, bool sync)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildEnable(motor->address, enable, sync, &frame);
    return (res == ZDT_OK) ? ZdtMotorSend(motor, &frame) : res;
}

ZDT_Result_e ZDTMotor_SetVelocity(ZDT_Motor_t *motor,
    int16_t rpm, uint16_t acceleration_rpm_s, bool sync)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    int32_t adj = motor->invert_direction ? -(int32_t) rpm : (int32_t) rpm;
    if ((adj < INT16_MIN) || (adj > INT16_MAX)) {
        return ZDT_ERROR_ARGUMENT;
    }
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildVelocity(
        motor->address, (int16_t) adj, acceleration_rpm_s, sync, &frame);
    return (res == ZDT_OK) ? ZdtMotorSend(motor, &frame) : res;
}

ZDT_Result_e ZDTMotor_MoveRelative(ZDT_Motor_t *motor, int32_t position,
    uint16_t rpm, uint16_t acceleration_rpm_s, uint16_t deceleration_rpm_s,
    bool sync)
{
    return ZdtMotorPositionCmd(
        motor, position, rpm, acceleration_rpm_s, deceleration_rpm_s, false, sync);
}

ZDT_Result_e ZDTMotor_MoveAbsolute(ZDT_Motor_t *motor, int32_t position,
    uint16_t rpm, uint16_t acceleration_rpm_s, uint16_t deceleration_rpm_s,
    bool sync)
{
    return ZdtMotorPositionCmd(
        motor, position, rpm, acceleration_rpm_s, deceleration_rpm_s, true, sync);
}

ZDT_Result_e ZDTMotor_Stop(ZDT_Motor_t *motor, bool sync)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildStop(motor->address, sync, &frame);
    return (res == ZDT_OK) ? ZdtMotorSend(motor, &frame) : res;
}

ZDT_Result_e ZDTMotor_ClearPosition(ZDT_Motor_t *motor)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildClearPosition(motor->address, &frame);
    return (res == ZDT_OK) ? ZdtMotorSend(motor, &frame) : res;
}

ZDT_Result_e ZDTMotor_ClearProtection(ZDT_Motor_t *motor)
{
    if (!ZdtMotorReady(motor)) {
        return ZDT_ERROR_NOT_INITIALIZED;
    }
    ZDT_Frame_t frame;
    ZDT_Result_e res = ZDTProtocol_BuildClearProtection(motor->address, &frame);
    return (res == ZDT_OK) ? ZdtMotorSend(motor, &frame) : res;
}

ZDT_Result_e ZDTMotor_RequestActualSpeed(ZDT_Motor_t *motor)
{
    return ZdtMotorReady(motor)
        ? ZDTBus_Request(motor->bus, motor->address, ZDT_CMD_QUERY_SPEED)
        : ZDT_ERROR_NOT_INITIALIZED;
}

ZDT_Result_e ZDTMotor_RequestActualPosition(ZDT_Motor_t *motor)
{
    return ZdtMotorReady(motor)
        ? ZDTBus_Request(motor->bus, motor->address, ZDT_CMD_QUERY_POSITION)
        : ZDT_ERROR_NOT_INITIALIZED;
}

ZDT_Result_e ZDTMotor_RequestStatus(ZDT_Motor_t *motor)
{
    return ZdtMotorReady(motor)
        ? ZDTBus_Request(motor->bus, motor->address, ZDT_CMD_QUERY_STATUS)
        : ZDT_ERROR_NOT_INITIALIZED;
}

bool ZDTMotor_GetStatus(const ZDT_Motor_t *motor, ZDT_MotorStatus_t *status)
{
    if (!ZdtMotorReady(motor) || (status == NULL)) {
        return false;
    }
    *status = motor->status;
    return true;
}

bool ZDTMotor_IsFresh(
    const ZDT_Motor_t *motor, uint32_t now_ms, uint32_t max_age_ms)
{
    if (!ZdtMotorReady(motor) || !motor->status.online) {
        return false;
    }
    return (uint32_t) (now_ms - motor->status.last_update_ms) <= max_age_ms;
}

void ZDTMotor_AcceptEvent(ZDT_Motor_t *motor, const ZDT_Event_t *event)
{
    if (!ZdtMotorReady(motor) || (event == NULL) ||
        (event->address != motor->address)) {
        return;
    }

    switch (event->type) {
    case ZDT_EVENT_ACK:
        motor->status.last_ack_command = event->command;
        motor->status.last_ack_status = event->status;
        motor->status.ack_valid = true;
        motor->status.online = true;
        motor->status.last_update_ms = event->timestamp_ms;
        motor->response_count++;
        if (event->status != 0x02U) {
            motor->error_count++;
        }
        break;
    case ZDT_EVENT_POSITION_REACHED:
        motor->status.position_reached = true;
        motor->status.online = true;
        motor->status.last_update_ms = event->timestamp_ms;
        motor->response_count++;
        break;
    case ZDT_EVENT_ACTUAL_SPEED:
        motor->status.actual_speed_rpm = (int16_t) event->value;
        motor->status.speed_valid = true;
        motor->status.online = true;
        motor->status.last_update_ms = event->timestamp_ms;
        motor->response_count++;
        break;
    case ZDT_EVENT_ACTUAL_POSITION:
        motor->status.actual_position = event->value;
        motor->status.position_valid = true;
        motor->status.online = true;
        motor->status.last_update_ms = event->timestamp_ms;
        motor->response_count++;
        break;
    case ZDT_EVENT_MOTOR_STATUS:
        motor->status.raw_status = (uint8_t) event->value;
        motor->status.enabled = (event->value & 0x01) != 0;
        motor->status.position_reached = (event->value & 0x02) != 0;
        motor->status.stalled = (event->value & 0x04) != 0;
        motor->status.stall_protected = (event->value & 0x08) != 0;
        motor->status.status_valid = true;
        motor->status.online = true;
        motor->status.last_update_ms = event->timestamp_ms;
        motor->response_count++;
        break;
    case ZDT_EVENT_DRIVER_ERROR:
    case ZDT_EVENT_INVALID_FRAME:
    case ZDT_EVENT_TX_ERROR:
        motor->error_count++;
        break;
    case ZDT_EVENT_QUERY_TIMEOUT:
        motor->status.online = false;
        motor->error_count++;
        break;
    default:
        break;
    }
}
