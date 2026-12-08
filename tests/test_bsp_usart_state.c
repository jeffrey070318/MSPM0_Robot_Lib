#include <assert.h>
#include <stdint.h>

#include "bsp_usart_state.h"

int main(void)
{
    BSP_UsartTxState_t tx;
    BSP_UsartTxState_Begin(&tx);
    assert(!BSP_UsartTxState_OnDataLoaded(&tx));
    assert(BSP_UsartTxState_OnEot(&tx));

    BSP_UsartTxState_Begin(&tx);
    assert(!BSP_UsartTxState_OnEot(&tx));
    assert(BSP_UsartTxState_OnDataLoaded(&tx));

    uint8_t storage[4];
    BSP_UsartRxRing_t ring;
    BSP_UsartRxRing_Init(&ring, storage, sizeof(storage));

    const uint8_t payload[6] = {1U, 2U, 3U, 4U, 5U, 6U};
    assert(BSP_UsartRxRing_Write(&ring, payload, 6U) == 4U);
    assert(ring.drop_count == 2U);
    assert(BSP_UsartRxRing_Count(&ring) == 4U);

    uint8_t out[4] = {0};
    assert(BSP_UsartRxRing_Read(&ring, out, 4U) == 4U);
    assert((out[0] == 1U) && (out[3] == 4U));
    assert(BSP_UsartRxRing_Count(&ring) == 0U);
    return 0;
}
