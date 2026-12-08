/**
 * @file zdt_protocol.h
 * @brief 张大头 X 固件串口命令帧组包与应答长度定义。
 */
#ifndef DEVICE_ZDT_PROTOCOL_H
#define DEVICE_ZDT_PROTOCOL_H

#include "zdt_types.h"

typedef enum {
    ZDT_CMD_CLEAR_POSITION = 0x0AU,
    ZDT_CMD_CLEAR_PROTECTION = 0x0EU,
    ZDT_CMD_QUERY_SPEED = 0x35U,
    ZDT_CMD_QUERY_POSITION = 0x36U,
    ZDT_CMD_QUERY_STATUS = 0x3AU,
    ZDT_CMD_ENABLE = 0xF3U,
    ZDT_CMD_VELOCITY = 0xF6U,
    ZDT_CMD_POSITION = 0xFDU,
    ZDT_CMD_STOP = 0xFEU,
    ZDT_CMD_SYNC = 0xFFU,
} ZDT_Command_e;

ZDT_Result_e ZDTProtocol_BuildEnable(uint8_t address,
    bool enable, bool sync, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildVelocity(uint8_t address,
    int16_t rpm, uint16_t acceleration_rpm_s, bool sync, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildPosition(uint8_t address,
    int32_t position, uint16_t rpm, uint16_t acceleration_rpm_s,
    uint16_t deceleration_rpm_s, bool absolute, bool sync, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildStop(
    uint8_t address, bool sync, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildSync(uint8_t address, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildClearPosition(uint8_t address, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildClearProtection(
    uint8_t address, ZDT_Frame_t *frame);
ZDT_Result_e ZDTProtocol_BuildQuery(
    uint8_t address, ZDT_Command_e command, ZDT_Frame_t *frame);

uint8_t ZDTProtocol_ResponseSize(uint8_t command);
bool ZDTProtocol_IsQueryCommand(uint8_t command);

#endif
