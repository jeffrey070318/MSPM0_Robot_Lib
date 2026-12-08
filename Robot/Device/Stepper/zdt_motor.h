/**
 * @file zdt_motor.h
 * @brief ZDT 步进单机对象接口（含状态时间戳与新鲜度判定）。
 */
#ifndef DEVICE_ZDT_MOTOR_H
#define DEVICE_ZDT_MOTOR_H

#include "zdt_bus.h"

typedef struct {
    uint8_t address;
    bool invert_direction;
} ZDT_MotorConfig_t;

typedef struct {
    int16_t actual_speed_rpm;
    int32_t actual_position;
    uint8_t raw_status;
    uint8_t last_ack_command;
    uint8_t last_ack_status;
    uint32_t last_update_ms;
    bool speed_valid;
    bool position_valid;
    bool status_valid;
    bool ack_valid;
    bool enabled;
    bool position_reached;
    bool stalled;
    bool stall_protected;
    bool online;
} ZDT_MotorStatus_t;

typedef struct ZDT_Motor {
    ZDT_Bus_t *bus;
    ZDT_MotorStatus_t status;
    uint8_t address;
    bool invert_direction;
    bool initialized;
    uint32_t response_count;
    uint32_t error_count;
} ZDT_Motor_t;

ZDT_Result_e ZDTMotor_Register(
    ZDT_Motor_t *motor, ZDT_Bus_t *bus, const ZDT_MotorConfig_t *config);
ZDT_Result_e ZDTMotor_Enable(ZDT_Motor_t *motor, bool enable, bool sync);
ZDT_Result_e ZDTMotor_SetVelocity(ZDT_Motor_t *motor,
    int16_t rpm, uint16_t acceleration_rpm_s, bool sync);
ZDT_Result_e ZDTMotor_MoveRelative(ZDT_Motor_t *motor, int32_t position,
    uint16_t rpm, uint16_t acceleration_rpm_s, uint16_t deceleration_rpm_s,
    bool sync);
ZDT_Result_e ZDTMotor_MoveAbsolute(ZDT_Motor_t *motor, int32_t position,
    uint16_t rpm, uint16_t acceleration_rpm_s, uint16_t deceleration_rpm_s,
    bool sync);
ZDT_Result_e ZDTMotor_Stop(ZDT_Motor_t *motor, bool sync);
ZDT_Result_e ZDTMotor_ClearPosition(ZDT_Motor_t *motor);
ZDT_Result_e ZDTMotor_ClearProtection(ZDT_Motor_t *motor);
ZDT_Result_e ZDTMotor_RequestActualSpeed(ZDT_Motor_t *motor);
ZDT_Result_e ZDTMotor_RequestActualPosition(ZDT_Motor_t *motor);
ZDT_Result_e ZDTMotor_RequestStatus(ZDT_Motor_t *motor);

bool ZDTMotor_GetStatus(const ZDT_Motor_t *motor, ZDT_MotorStatus_t *status);
bool ZDTMotor_IsFresh(
    const ZDT_Motor_t *motor, uint32_t now_ms, uint32_t max_age_ms);

/* 仅由 ZDTBus 内部事件分发调用。 */
void ZDTMotor_AcceptEvent(ZDT_Motor_t *motor, const ZDT_Event_t *event);

#endif
