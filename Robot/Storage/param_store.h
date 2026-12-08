/**
 * @file param_store.h
 * @brief 双扇区 Ping-Pong 掉电保护参数存取（64 位 ECC 对齐 + CRC32 校验 + 零堆分配）。
 */
#ifndef ROBOT_PARAM_STORE_H
#define ROBOT_PARAM_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "bsp_def.h"

#define PARAM_STORE_MAX_PAYLOAD_BYTES 240U
#define PARAM_STORE_SECTOR_BYTES      1024U
#define PARAM_STORE_ALIGN_BYTES       8U

typedef struct {
    BSP_Status_e (*read)(void *ctx, uint32_t addr, void *out, uint32_t len);
    BSP_Status_e (*erase_sector)(void *ctx, uint32_t addr);
    BSP_Status_e (*write)(void *ctx, uint32_t addr, const void *data, uint32_t len);
    void *ctx;
} ParamStore_Backend_t;

typedef struct {
    ParamStore_Backend_t backend;
    uint32_t slot_addr[2];
    uint16_t schema_version;
    uint32_t active_seq;
    int8_t active_slot; /* -1 表示两槽均无有效数据，0 或 1 为当前最新有效槽 */
    bool initialized;
} ParamStore_t;

/* 通用初始化（支持主机单测注入内存模拟后端）。 */
bool ParamStore_Init(ParamStore_t *store, const ParamStore_Backend_t *backend,
    uint32_t slot0_addr, uint32_t slot1_addr, uint16_t schema_version);

#ifndef BSP_HOST_TEST
/* 一键绑定片内 Flash 保留参数区的前两个 1 KB 扇区。 */
bool ParamStore_InitFlash(
    ParamStore_t *store, uint32_t base_addr, uint16_t schema_version);
#endif

/* 从当前最新合法槽加载参数结构体；若无有效记录或版本/长度不符返回 false。 */
bool ParamStore_Load(ParamStore_t *store, void *out_data, uint16_t data_len);

/* 向备用槽擦写新参数并回读校验；写入中途断电不破坏另一槽旧参数。 */
BSP_Status_e ParamStore_Save(
    ParamStore_t *store, const void *data, uint16_t data_len);

/* 清除两个槽位数据，恢复出厂空状态。 */
BSP_Status_e ParamStore_EraseAll(ParamStore_t *store);

#endif
