/**
 * @file param_store.c
 * @brief 双扇区 Ping-Pong 掉电保护参数存取实现。
 */
#include "param_store.h"

#include <string.h>

#ifndef BSP_HOST_TEST
#include "bsp_flash.h"
#endif

#define PARAM_STORE_MAGIC 0x50524D31UL /* "PRM1" */

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t payload_len;
    uint32_t sequence;
    uint32_t crc32;
} ParamStore_Header_t;

_Static_assert((sizeof(ParamStore_Header_t) % PARAM_STORE_ALIGN_BYTES) == 0U,
    "ParamStore_Header_t must be 8-byte aligned for MSPM0 Flash ECC");

static uint32_t ParamStoreCrcUpdate(
    uint32_t crc, const uint8_t *data, uint32_t len)
{
    for (uint32_t i = 0U; i < len; ++i) {
        crc ^= (uint32_t) data[i];
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            uint32_t mask = (uint32_t) -(int32_t) (crc & 1U);
            crc = (crc >> 1U) ^ (0xEDB88320UL & mask);
        }
    }
    return crc;
}

static uint32_t ParamStoreAlignUp8(uint32_t value)
{
    return (value + (PARAM_STORE_ALIGN_BYTES - 1U)) &
           ~(PARAM_STORE_ALIGN_BYTES - 1U);
}

static uint32_t ParamStoreComputeRecordCrc(
    const ParamStore_Header_t *hdr, const uint8_t *payload)
{
    uint8_t head_bytes[12];
    memcpy(head_bytes, hdr, sizeof(head_bytes));
    uint32_t crc = 0xFFFFFFFFUL;
    crc = ParamStoreCrcUpdate(crc, head_bytes, (uint32_t) sizeof(head_bytes));
    crc = ParamStoreCrcUpdate(crc, payload, hdr->payload_len);
    return ~crc;
}

static bool ParamStoreValidateSlot(const ParamStore_t *store, uint8_t slot,
    ParamStore_Header_t *out_hdr, uint8_t *out_payload)
{
    ParamStore_Header_t hdr = {0};
    if (store->backend.read(store->backend.ctx, store->slot_addr[slot], &hdr,
            sizeof(hdr)) != BSP_OK) {
        return false;
    }
    if ((hdr.magic != PARAM_STORE_MAGIC) ||
        (hdr.version != store->schema_version) ||
        (hdr.payload_len == 0U) ||
        (hdr.payload_len > PARAM_STORE_MAX_PAYLOAD_BYTES)) {
        return false;
    }

    uint8_t local_buf[PARAM_STORE_MAX_PAYLOAD_BYTES];
    uint8_t *dst = (out_payload != NULL) ? out_payload : local_buf;
    if (store->backend.read(store->backend.ctx,
            store->slot_addr[slot] + (uint32_t) sizeof(hdr), dst,
            hdr.payload_len) != BSP_OK) {
        return false;
    }

    if (ParamStoreComputeRecordCrc(&hdr, dst) != hdr.crc32) {
        return false;
    }

    if (out_hdr != NULL) {
        *out_hdr = hdr;
    }
    return true;
}

static void ParamStoreScanSlots(ParamStore_t *store)
{
    store->active_slot = -1;
    store->active_seq = 0U;

    for (uint8_t slot = 0U; slot < 2U; ++slot) {
        ParamStore_Header_t hdr = {0};
        if (ParamStoreValidateSlot(store, slot, &hdr, NULL)) {
            if ((store->active_slot < 0) ||
                ((int32_t) (hdr.sequence - store->active_seq) > 0)) {
                store->active_slot = (int8_t) slot;
                store->active_seq = hdr.sequence;
            }
        }
    }
}

bool ParamStore_Init(ParamStore_t *store, const ParamStore_Backend_t *backend,
    uint32_t slot0_addr, uint32_t slot1_addr, uint16_t schema_version)
{
    if ((store == NULL) || (backend == NULL) || (backend->read == NULL) ||
        (backend->erase_sector == NULL) || (backend->write == NULL) ||
        (slot0_addr == slot1_addr)) {
        return false;
    }

    memset(store, 0, sizeof(*store));
    store->backend = *backend;
    store->slot_addr[0] = slot0_addr;
    store->slot_addr[1] = slot1_addr;
    store->schema_version = schema_version;
    store->initialized = true;
    ParamStoreScanSlots(store);
    return true;
}

#ifndef BSP_HOST_TEST
static BSP_Status_e FlashBackendRead(
    void *ctx, uint32_t addr, void *out, uint32_t len)
{
    (void) ctx;
    return BSP_Flash_Read(addr, out, len);
}

static BSP_Status_e FlashBackendErase(void *ctx, uint32_t addr)
{
    (void) ctx;
    return BSP_Flash_EraseSectors(addr, 1U);
}

static BSP_Status_e FlashBackendWrite(
    void *ctx, uint32_t addr, const void *data, uint32_t len)
{
    (void) ctx;
    return BSP_Flash_Write(addr, data, len);
}

bool ParamStore_InitFlash(
    ParamStore_t *store, uint32_t base_addr, uint16_t schema_version)
{
    if (base_addr == 0U) {
        base_addr = BSP_FLASH_STORAGE_START_ADDR;
    }
    ParamStore_Backend_t backend = {
        .read = FlashBackendRead,
        .erase_sector = FlashBackendErase,
        .write = FlashBackendWrite,
        .ctx = NULL,
    };
    return ParamStore_Init(store, &backend, base_addr,
        base_addr + PARAM_STORE_SECTOR_BYTES, schema_version);
}
#endif

bool ParamStore_Load(ParamStore_t *store, void *out_data, uint16_t data_len)
{
    if ((store == NULL) || !store->initialized || (out_data == NULL) ||
        (data_len == 0U) || (data_len > PARAM_STORE_MAX_PAYLOAD_BYTES)) {
        return false;
    }
    if (store->active_slot < 0) {
        return false;
    }

    ParamStore_Header_t hdr = {0};
    uint8_t buf[PARAM_STORE_MAX_PAYLOAD_BYTES];
    if (!ParamStoreValidateSlot(store, (uint8_t) store->active_slot, &hdr, buf)) {
        return false;
    }
    if (hdr.payload_len != data_len) {
        return false;
    }

    memcpy(out_data, buf, data_len);
    return true;
}

BSP_Status_e ParamStore_Save(
    ParamStore_t *store, const void *data, uint16_t data_len)
{
    if ((store == NULL) || !store->initialized || (data == NULL) ||
        (data_len == 0U) || (data_len > PARAM_STORE_MAX_PAYLOAD_BYTES)) {
        return BSP_INVALID_ARG;
    }

    uint8_t target_slot = (store->active_slot == 0) ? 1U : 0U;
    uint32_t next_seq = (store->active_slot < 0) ? 1U : (store->active_seq + 1U);

    /* 构造 8 字节对齐写入镜像，满足 MSPM0 硬件 64 位 ECC 编程粒度。 */
    uint32_t raw_len = (uint32_t) sizeof(ParamStore_Header_t) + data_len;
    uint32_t aligned_len = ParamStoreAlignUp8(raw_len);
    uint8_t image[sizeof(ParamStore_Header_t) + PARAM_STORE_MAX_PAYLOAD_BYTES];
    memset(image, 0xFF, aligned_len);

    ParamStore_Header_t hdr = {
        .magic = PARAM_STORE_MAGIC,
        .version = store->schema_version,
        .payload_len = data_len,
        .sequence = next_seq,
        .crc32 = 0U,
    };
    hdr.crc32 = ParamStoreComputeRecordCrc(&hdr, (const uint8_t *) data);

    memcpy(image, &hdr, sizeof(hdr));
    memcpy(&image[sizeof(hdr)], data, data_len);

    BSP_Status_e st =
        store->backend.erase_sector(store->backend.ctx, store->slot_addr[target_slot]);
    if (st != BSP_OK) {
        return st;
    }

    st = store->backend.write(
        store->backend.ctx, store->slot_addr[target_slot], image, aligned_len);
    if (st != BSP_OK) {
        return st;
    }

    if (!ParamStoreValidateSlot(store, target_slot, NULL, NULL)) {
        return BSP_ERROR;
    }

    store->active_slot = (int8_t) target_slot;
    store->active_seq = next_seq;
    return BSP_OK;
}

BSP_Status_e ParamStore_EraseAll(ParamStore_t *store)
{
    if ((store == NULL) || !store->initialized) {
        return BSP_INVALID_ARG;
    }
    BSP_Status_e st0 = store->backend.erase_sector(store->backend.ctx, store->slot_addr[0]);
    BSP_Status_e st1 = store->backend.erase_sector(store->backend.ctx, store->slot_addr[1]);
    store->active_slot = -1;
    store->active_seq = 0U;
    return ((st0 == BSP_OK) && (st1 == BSP_OK)) ? BSP_OK : BSP_ERROR;
}
