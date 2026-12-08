#include "zdt_protocol.h"

#include <limits.h>
#include <stddef.h>

static bool ZDTProtocolAddressIsValid(uint8_t address, bool allow_broadcast)
{
    return (address != ZDT_BROADCAST_ADDRESS) || allow_broadcast;
}

static uint32_t ZDTProtocolMagnitude32(int32_t value)
{
    return (value >= 0) ? (uint32_t) value :
        (uint32_t) (-(int64_t) value);
}

static uint16_t ZDTProtocolMagnitude16(int16_t value)
{
    return (value >= 0) ? (uint16_t) value :
        (uint16_t) (-(int32_t) value);
}

static void ZDTProtocolWriteU16BE(uint8_t *target, uint16_t value)
{
    target[0] = (uint8_t) (value >> 8U);
    target[1] = (uint8_t) value;
}

static void ZDTProtocolWriteU32BE(uint8_t *target, uint32_t value)
{
    target[0] = (uint8_t) (value >> 24U);
    target[1] = (uint8_t) (value >> 16U);
    target[2] = (uint8_t) (value >> 8U);
    target[3] = (uint8_t) value;
}

ZDT_Result_e ZDTProtocol_BuildEnable(uint8_t address,
    bool enable, bool sync, ZDT_Frame_t *frame)
{
    if ((frame == NULL) ||
        !ZDTProtocolAddressIsValid(address, true)) {
        return ZDT_ERROR_ARGUMENT;
    }
    const uint8_t data[] = {
        address, ZDT_CMD_ENABLE, 0xABU, enable ? 1U : 0U,
        sync ? 1U : 0U, ZDT_FRAME_END,
    };
    for (uint8_t i = 0U; i < sizeof(data); ++i) {
        frame->data[i] = data[i];
    }
    frame->size = sizeof(data);
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildVelocity(uint8_t address,
    int16_t rpm, uint16_t acceleration_rpm_s, bool sync,
    ZDT_Frame_t *frame)
{
    const uint16_t speed = ZDTProtocolMagnitude16(rpm);
    if ((frame == NULL) || (speed > ZDT_X_MAX_SPEED_RPM) ||
        !ZDTProtocolAddressIsValid(address, true)) {
        return ZDT_ERROR_ARGUMENT;
    }

    frame->data[0] = address;
    frame->data[1] = ZDT_CMD_VELOCITY;
    frame->data[2] = (rpm < 0) ? 1U : 0U;
    ZDTProtocolWriteU16BE(&frame->data[3], acceleration_rpm_s);
    ZDTProtocolWriteU16BE(&frame->data[5], speed);
    frame->data[7] = sync ? 1U : 0U;
    frame->data[8] = ZDT_FRAME_END;
    frame->size = 9U;
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildPosition(uint8_t address,
    int32_t position, uint16_t rpm, uint16_t acceleration_rpm_s,
    uint16_t deceleration_rpm_s, bool absolute, bool sync,
    ZDT_Frame_t *frame)
{
    if ((frame == NULL) || (rpm > ZDT_X_MAX_SPEED_RPM) ||
        !ZDTProtocolAddressIsValid(address, true)) {
        return ZDT_ERROR_ARGUMENT;
    }

    frame->data[0] = address;
    frame->data[1] = ZDT_CMD_POSITION;
    frame->data[2] = (position < 0) ? 1U : 0U;
    ZDTProtocolWriteU16BE(&frame->data[3], acceleration_rpm_s);
    ZDTProtocolWriteU16BE(&frame->data[5], deceleration_rpm_s);
    ZDTProtocolWriteU16BE(&frame->data[7], rpm);
    ZDTProtocolWriteU32BE(
        &frame->data[9], ZDTProtocolMagnitude32(position));
    frame->data[13] = absolute ? 1U : 0U;
    frame->data[14] = sync ? 1U : 0U;
    frame->data[15] = ZDT_FRAME_END;
    frame->size = 16U;
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildStop(
    uint8_t address, bool sync, ZDT_Frame_t *frame)
{
    if ((frame == NULL) ||
        !ZDTProtocolAddressIsValid(address, true)) {
        return ZDT_ERROR_ARGUMENT;
    }
    const uint8_t data[] = {
        address, ZDT_CMD_STOP, 0x98U,
        sync ? 1U : 0U, ZDT_FRAME_END,
    };
    for (uint8_t i = 0U; i < sizeof(data); ++i) {
        frame->data[i] = data[i];
    }
    frame->size = sizeof(data);
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildSync(uint8_t address, ZDT_Frame_t *frame)
{
    if ((frame == NULL) ||
        !ZDTProtocolAddressIsValid(address, true)) {
        return ZDT_ERROR_ARGUMENT;
    }
    const uint8_t data[] = {
        address, ZDT_CMD_SYNC, 0x66U, ZDT_FRAME_END,
    };
    for (uint8_t i = 0U; i < sizeof(data); ++i) {
        frame->data[i] = data[i];
    }
    frame->size = sizeof(data);
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildClearPosition(
    uint8_t address, ZDT_Frame_t *frame)
{
    if ((frame == NULL) || (address == ZDT_BROADCAST_ADDRESS)) {
        return ZDT_ERROR_ARGUMENT;
    }
    const uint8_t data[] = {
        address, ZDT_CMD_CLEAR_POSITION, 0x6DU, ZDT_FRAME_END,
    };
    for (uint8_t i = 0U; i < sizeof(data); ++i) {
        frame->data[i] = data[i];
    }
    frame->size = sizeof(data);
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildClearProtection(
    uint8_t address, ZDT_Frame_t *frame)
{
    if ((frame == NULL) || (address == ZDT_BROADCAST_ADDRESS)) {
        return ZDT_ERROR_ARGUMENT;
    }
    const uint8_t data[] = {
        address, ZDT_CMD_CLEAR_PROTECTION, 0x52U, ZDT_FRAME_END,
    };
    for (uint8_t i = 0U; i < sizeof(data); ++i) {
        frame->data[i] = data[i];
    }
    frame->size = sizeof(data);
    return ZDT_OK;
}

ZDT_Result_e ZDTProtocol_BuildQuery(
    uint8_t address, ZDT_Command_e command, ZDT_Frame_t *frame)
{
    if ((frame == NULL) || (address == ZDT_BROADCAST_ADDRESS) ||
        !ZDTProtocol_IsQueryCommand((uint8_t) command)) {
        return ZDT_ERROR_ARGUMENT;
    }
    frame->data[0] = address;
    frame->data[1] = (uint8_t) command;
    frame->data[2] = ZDT_FRAME_END;
    frame->size = 3U;
    return ZDT_OK;
}

uint8_t ZDTProtocol_ResponseSize(uint8_t command)
{
    switch (command) {
    case ZDT_CMD_QUERY_SPEED:
        return 6U;
    case ZDT_CMD_QUERY_POSITION:
        return 8U;
    case ZDT_CMD_QUERY_STATUS:
    case ZDT_CMD_CLEAR_POSITION:
    case ZDT_CMD_CLEAR_PROTECTION:
    case ZDT_CMD_ENABLE:
    case ZDT_CMD_VELOCITY:
    case ZDT_CMD_POSITION:
    case ZDT_CMD_STOP:
    case ZDT_CMD_SYNC:
    case 0x00U:
        return 4U;
    default:
        return 0U;
    }
}

bool ZDTProtocol_IsQueryCommand(uint8_t command)
{
    return (command == ZDT_CMD_QUERY_SPEED) ||
        (command == ZDT_CMD_QUERY_POSITION) ||
        (command == ZDT_CMD_QUERY_STATUS);
}
