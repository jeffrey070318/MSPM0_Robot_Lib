/**
 * @file zdt_port.h
 * @brief ZDT 总线发送端口解析接口。
 */
#ifndef DEVICE_ZDT_PORT_H
#define DEVICE_ZDT_PORT_H

#include "zdt_types.h"

ZDT_Result_e ZDTPort_Resolve(
    const ZDT_BusConfig_t *config, ZDT_Transport_t *transport);

#endif
