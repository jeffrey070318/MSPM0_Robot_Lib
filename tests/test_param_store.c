#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "param_store.h"

#define MOCK_BASE_ADDR 0x10000U

typedef struct {
    uint8_t mem[2 * PARAM_STORE_SECTOR_BYTES];
    bool fail_next_write;
    bool partial_corrupt_next_write;
} MockFlash_t;

typedef struct {
    float kp;
    float ki;
    int32_t offset;
} SampleParams_t;

static BSP_Status_e MockRead(void *ctx, uint32_t addr, void *out, uint32_t len)
{
    MockFlash_t *f = (MockFlash_t *) ctx;
    if ((addr < MOCK_BASE_ADDR) ||
        ((addr - MOCK_BASE_ADDR) + len > sizeof(f->mem))) {
        return BSP_INVALID_ARG;
    }
    memcpy(out, &f->mem[addr - MOCK_BASE_ADDR], len);
    return BSP_OK;
}

static BSP_Status_e MockErase(void *ctx, uint32_t addr)
{
    MockFlash_t *f = (MockFlash_t *) ctx;
    if ((addr < MOCK_BASE_ADDR) ||
        ((addr - MOCK_BASE_ADDR) + PARAM_STORE_SECTOR_BYTES > sizeof(f->mem))) {
        return BSP_INVALID_ARG;
    }
    memset(&f->mem[addr - MOCK_BASE_ADDR], 0xFF, PARAM_STORE_SECTOR_BYTES);
    return BSP_OK;
}

static BSP_Status_e MockWrite(
    void *ctx, uint32_t addr, const void *data, uint32_t len)
{
    MockFlash_t *f = (MockFlash_t *) ctx;
    assert((addr % PARAM_STORE_ALIGN_BYTES) == 0U);
    assert((len % PARAM_STORE_ALIGN_BYTES) == 0U);
    if (f->fail_next_write) {
        f->fail_next_write = false;
        return BSP_ERROR;
    }
    memcpy(&f->mem[addr - MOCK_BASE_ADDR], data, len);
    if (f->partial_corrupt_next_write) {
        f->partial_corrupt_next_write = false;
        /* 模拟掉电导致载荷区未写完（避开末尾对齐填充字节）。 */
        f->mem[(addr - MOCK_BASE_ADDR) + 16U] ^= 0x5AU;
    }
    return BSP_OK;
}

int main(void)
{
    MockFlash_t flash;
    memset(flash.mem, 0xFF, sizeof(flash.mem));
    flash.fail_next_write = false;
    flash.partial_corrupt_next_write = false;

    ParamStore_Backend_t backend = {
        .read = MockRead,
        .erase_sector = MockErase,
        .write = MockWrite,
        .ctx = &flash,
    };

    ParamStore_t store;
    assert(ParamStore_Init(&store, &backend, MOCK_BASE_ADDR,
        MOCK_BASE_ADDR + PARAM_STORE_SECTOR_BYTES, 1U));

    SampleParams_t loaded = {0};
    assert(!ParamStore_Load(&store, &loaded, sizeof(loaded)));

    /* 首次写入槽 0，重启后应完整读出。 */
    SampleParams_t p1 = {.kp = 1.5f, .ki = 0.25f, .offset = -12};
    assert(ParamStore_Save(&store, &p1, sizeof(p1)) == BSP_OK);
    assert(store.active_slot == 0);

    ParamStore_t reboot1;
    assert(ParamStore_Init(&reboot1, &backend, MOCK_BASE_ADDR,
        MOCK_BASE_ADDR + PARAM_STORE_SECTOR_BYTES, 1U));
    assert(ParamStore_Load(&reboot1, &loaded, sizeof(loaded)));
    assert((loaded.kp == 1.5f) && (loaded.ki == 0.25f) && (loaded.offset == -12));

    /* 第二次写入自动轮换到槽 1，重启后选中序号更大的槽 1。 */
    SampleParams_t p2 = {.kp = 3.0f, .ki = 0.5f, .offset = 42};
    assert(ParamStore_Save(&reboot1, &p2, sizeof(p2)) == BSP_OK);
    assert(reboot1.active_slot == 1);

    /* 第三次写回槽 0 时模拟中途掉电损坏：重启后必须无损回退到槽 1 的 p2！ */
    flash.partial_corrupt_next_write = true;
    SampleParams_t p3 = {.kp = 9.0f, .ki = 9.0f, .offset = 999};
    assert(ParamStore_Save(&reboot1, &p3, sizeof(p3)) == BSP_ERROR);

    ParamStore_t reboot2;
    assert(ParamStore_Init(&reboot2, &backend, MOCK_BASE_ADDR,
        MOCK_BASE_ADDR + PARAM_STORE_SECTOR_BYTES, 1U));
    assert(reboot2.active_slot == 1);
    assert(ParamStore_Load(&reboot2, &loaded, sizeof(loaded)));
    assert((loaded.kp == 3.0f) && (loaded.ki == 0.5f) && (loaded.offset == 42));

    /* 版本号不匹配时拒绝误读旧结构。 */
    ParamStore_t wrong_ver;
    assert(ParamStore_Init(&wrong_ver, &backend, MOCK_BASE_ADDR,
        MOCK_BASE_ADDR + PARAM_STORE_SECTOR_BYTES, 2U));
    assert(!ParamStore_Load(&wrong_ver, &loaded, sizeof(loaded)));
    return 0;
}
