/**
 * @file bsp_usart.c
 * @brief 静态池三路全异步串口驱动实现，每路拥有独立发送状态与环形接收缓冲。
 */
#include "bsp_usart.h"

#include <string.h>

#include "bsp_time.h"

#define BSP_USART_FIFO_DRAIN_LIMIT 16U

#define BSP_USART_RX_ERROR_MASK                                      \
    (DL_UART_MAIN_INTERRUPT_OVERRUN_ERROR |                          \
     DL_UART_MAIN_INTERRUPT_BREAK_ERROR |                            \
     DL_UART_MAIN_INTERRUPT_PARITY_ERROR |                           \
     DL_UART_MAIN_INTERRUPT_FRAMING_ERROR |                          \
     DL_UART_MAIN_INTERRUPT_NOISE_ERROR)

#define BSP_USART_RX_IRQ_MASK                                        \
    (DL_UART_MAIN_INTERRUPT_DMA_DONE_RX |                            \
     DL_UART_MAIN_INTERRUPT_RX_TIMEOUT_ERROR |                       \
     DL_UART_MAIN_INTERRUPT_RX | BSP_USART_RX_ERROR_MASK)

#define BSP_USART_TX_IRQ_MASK                                        \
    (DL_UART_MAIN_INTERRUPT_TX |                                     \
     DL_UART_MAIN_INTERRUPT_DMA_DONE_TX |                            \
     DL_UART_MAIN_INTERRUPT_EOT_DONE)

static BSP_Usart_t g_usart_pool[BSP_UART_COUNT];

static void UsartArmRxDma(BSP_Usart_t *u)
{
    const BSP_UartHw_t *hw = u->hw;
    DL_UART_Main_disableDMAReceiveEvent(hw->regs, DL_UART_DMA_INTERRUPT_RX);
    DL_DMA_disableChannel(DMA, hw->rx_dma_channel);
    DL_UART_Main_clearInterruptStatus(hw->regs, BSP_USART_RX_IRQ_MASK);

    DL_DMA_setSrcAddr(DMA, hw->rx_dma_channel, (uint32_t) &hw->regs->RXDATA);
    DL_DMA_setDestAddr(DMA, hw->rx_dma_channel, (uint32_t) u->rx_dma_buf);
    DL_DMA_setTransferSize(DMA, hw->rx_dma_channel, u->rx_chunk_size);
    DL_DMA_enableChannel(DMA, hw->rx_dma_channel);
    DL_UART_Main_enableDMAReceiveEvent(hw->regs, DL_UART_DMA_INTERRUPT_RX);
}

static void UsartCollectRx(BSP_Usart_t *u)
{
    const BSP_UartHw_t *hw = u->hw;
    DL_UART_Main_disableDMAReceiveEvent(hw->regs, DL_UART_DMA_INTERRUPT_RX);
    DL_DMA_disableChannel(DMA, hw->rx_dma_channel);

    uint16_t remaining = DL_DMA_getTransferSize(DMA, hw->rx_dma_channel);
    uint16_t dma_bytes = (remaining <= u->rx_chunk_size)
        ? (uint16_t) (u->rx_chunk_size - remaining)
        : 0U;

    bool got_data = false;
    if (dma_bytes > 0U) {
        (void) BSP_UsartRxRing_Write(&u->rx_ring, u->rx_dma_buf, dma_bytes);
        got_data = true;
    }

    uint8_t fifo_buf[BSP_USART_FIFO_DRAIN_LIMIT];
    uint16_t fifo_cnt = 0U;
    while (!DL_UART_Main_isRXFIFOEmpty(hw->regs)) {
        fifo_buf[fifo_cnt++] = (uint8_t) DL_UART_Main_receiveData(hw->regs);
        if (fifo_cnt == BSP_USART_FIFO_DRAIN_LIMIT) {
            (void) BSP_UsartRxRing_Write(&u->rx_ring, fifo_buf, fifo_cnt);
            fifo_cnt = 0U;
            got_data = true;
        }
    }
    if (fifo_cnt > 0U) {
        (void) BSP_UsartRxRing_Write(&u->rx_ring, fifo_buf, fifo_cnt);
        got_data = true;
    }

    UsartArmRxDma(u);

    if (got_data && (u->rx_cb != NULL)) {
        u->rx_cb(u->cb_context);
    }
}

static void UsartFinishAsyncTx(BSP_Usart_t *u)
{
    DL_UART_Main_disableInterrupt(u->hw->regs, BSP_USART_TX_IRQ_MASK);
    DL_DMA_disableChannel(DMA, u->hw->tx_dma_channel);
    u->tx_size = 0U;
    u->tx_index = 0U;
    u->tx_busy = false;
    BSP_UsartTxState_Reset(&u->tx_state);

    if (u->tx_done_cb != NULL) {
        u->tx_done_cb(u->cb_context);
    }
}

BSP_Usart_t *BSP_Usart_Register(const BSP_UsartConfig_t *config)
{
    if ((config == NULL) || ((uint32_t) config->id >= (uint32_t) BSP_UART_COUNT)) {
        return NULL;
    }
    const BSP_UartHw_t *hw = BSP_Board_GetUartHw(config->id);
    if ((hw == NULL) || (hw->regs == NULL)) {
        return NULL;
    }

    uint16_t chunk = config->rx_chunk_size;
    if ((chunk == 0U) || (chunk > BSP_USART_RX_DMA_CHUNK)) {
        chunk = BSP_USART_RX_DMA_CHUNK;
    }

    uint32_t primask = BSP_EnterCritical();
    BSP_Usart_t *u = &g_usart_pool[config->id];
    if (u->in_use) {
        BSP_ExitCritical(primask);
        return NULL;
    }

    memset(u, 0, sizeof(*u));
    u->hw = hw;
    u->id = config->id;
    u->rx_chunk_size = chunk;
    u->rx_cb = config->rx_cb;
    u->tx_done_cb = config->tx_done_cb;
    u->cb_context = config->cb_context;
    BSP_UsartRxRing_Init(&u->rx_ring, u->rx_ring_buf, BSP_USART_RX_RING_SIZE);
    BSP_UsartTxState_Reset(&u->tx_state);
    u->in_use = true;

    /* 关闭上电残留的 TX 中断并启动 DMA 接收。 */
    DL_UART_Main_disableInterrupt(hw->regs, BSP_USART_TX_IRQ_MASK);
    DL_UART_Main_clearInterruptStatus(hw->regs, BSP_USART_TX_IRQ_MASK);
    DL_DMA_disableChannel(DMA, hw->tx_dma_channel);
    UsartArmRxDma(u);

    NVIC_ClearPendingIRQ(hw->irqn);
    NVIC_SetPriority(hw->irqn, 2U);
    NVIC_EnableIRQ(hw->irqn);
    BSP_ExitCritical(primask);
    return u;
}

BSP_Usart_t *BSP_Usart_Get(BSP_UartId_e id)
{
    if ((uint32_t) id >= (uint32_t) BSP_UART_COUNT) {
        return NULL;
    }
    return g_usart_pool[id].in_use ? &g_usart_pool[id] : NULL;
}

void BSP_Usart_Unregister(BSP_Usart_t *usart)
{
    if ((usart == NULL) || !usart->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    const BSP_UartHw_t *hw = usart->hw;
    NVIC_DisableIRQ(hw->irqn);
    DL_UART_Main_disableInterrupt(
        hw->regs, BSP_USART_RX_IRQ_MASK | BSP_USART_TX_IRQ_MASK);
    DL_UART_Main_disableDMAReceiveEvent(hw->regs, DL_UART_DMA_INTERRUPT_RX);
    DL_DMA_disableChannel(DMA, hw->rx_dma_channel);
    DL_DMA_disableChannel(DMA, hw->tx_dma_channel);
    memset(usart, 0, sizeof(*usart));
    BSP_ExitCritical(primask);
}

static BSP_Status_e UsartSendBlocking(
    BSP_Usart_t *u, const uint8_t *data, uint16_t size)
{
    uint32_t primask = BSP_EnterCritical();
    if (u->tx_busy) {
        BSP_ExitCritical(primask);
        return BSP_BUSY;
    }
    u->tx_busy = true;
    DL_UART_Main_disableInterrupt(u->hw->regs, BSP_USART_TX_IRQ_MASK);
    BSP_ExitCritical(primask);

    uint32_t start_us = BSP_Time_GetUs();
    for (uint16_t i = 0U; i < size; ++i) {
        while (DL_UART_Main_isTXFIFOFull(u->hw->regs)) {
            if ((uint32_t) (BSP_Time_GetUs() - start_us) >=
                BSP_USART_BLOCK_TIMEOUT_US) {
                u->tx_busy = false;
                return BSP_TIMEOUT;
            }
        }
        DL_UART_Main_transmitData(u->hw->regs, data[i]);
    }

    while (DL_UART_Main_isBusy(u->hw->regs)) {
        if ((uint32_t) (BSP_Time_GetUs() - start_us) >=
            BSP_USART_BLOCK_TIMEOUT_US) {
            u->tx_busy = false;
            return BSP_TIMEOUT;
        }
    }

    u->tx_busy = false;
    return BSP_OK;
}

static BSP_Status_e UsartSendAsync(
    BSP_Usart_t *u, const uint8_t *data, uint16_t size, bool use_dma)
{
    if (size > BSP_USART_TX_BUF_SIZE) {
        return BSP_INVALID_ARG;
    }

    uint32_t primask = BSP_EnterCritical();
    if (u->tx_busy) {
        BSP_ExitCritical(primask);
        return BSP_BUSY;
    }

    const BSP_UartHw_t *hw = u->hw;
    DL_UART_Main_disableInterrupt(hw->regs, BSP_USART_TX_IRQ_MASK);
    DL_UART_Main_clearInterruptStatus(hw->regs, BSP_USART_TX_IRQ_MASK);
    u->tx_busy = true;
    u->tx_size = size;
    u->tx_index = 0U;
    BSP_UsartTxState_Begin(&u->tx_state);
    memcpy(u->tx_buf, data, size);

    if (use_dma) {
        DL_DMA_disableChannel(DMA, hw->tx_dma_channel);
        DL_DMA_setSrcAddr(DMA, hw->tx_dma_channel, (uint32_t) u->tx_buf);
        DL_DMA_setDestAddr(
            DMA, hw->tx_dma_channel, (uint32_t) &hw->regs->TXDATA);
        DL_DMA_setTransferSize(DMA, hw->tx_dma_channel, size);
        DL_UART_Main_enableInterrupt(hw->regs,
            DL_UART_MAIN_INTERRUPT_DMA_DONE_TX |
                DL_UART_MAIN_INTERRUPT_EOT_DONE);
        DL_DMA_enableChannel(DMA, hw->tx_dma_channel);
    } else {
        DL_UART_Main_enableInterrupt(hw->regs,
            DL_UART_MAIN_INTERRUPT_TX | DL_UART_MAIN_INTERRUPT_EOT_DONE);
    }
    BSP_ExitCritical(primask);
    return BSP_OK;
}

BSP_Status_e BSP_Usart_Send(BSP_Usart_t *usart, const uint8_t *data,
    uint16_t size, BSP_UartTxMode_e mode)
{
    if ((usart == NULL) || !usart->in_use || (data == NULL) || (size == 0U)) {
        return BSP_INVALID_ARG;
    }

    switch (mode) {
    case BSP_UART_TX_BLOCKING:
        return UsartSendBlocking(usart, data, size);
    case BSP_UART_TX_IT:
        return UsartSendAsync(usart, data, size, false);
    case BSP_UART_TX_DMA:
        return UsartSendAsync(usart, data, size, true);
    default:
        return BSP_INVALID_ARG;
    }
}

bool BSP_Usart_IsTxReady(const BSP_Usart_t *usart)
{
    return (usart != NULL) && usart->in_use && !usart->tx_busy;
}

BSP_Status_e BSP_Usart_SetBaudrate(BSP_Usart_t *usart, uint32_t baudrate)
{
    if ((usart == NULL) || !usart->in_use || (baudrate == 0U)) {
        return BSP_INVALID_ARG;
    }
    if (usart->tx_busy) {
        return BSP_BUSY;
    }

    /* 80 MHz 主频下 UART 挂在 40 MHz ULPCLK；32 MHz 下与主频一致。 */
    uint32_t bus_clk = (CPUCLK_FREQ >= 64000000U) ? (CPUCLK_FREQ / 2U) : CPUCLK_FREQ;
    uint32_t primask = BSP_EnterCritical();
    DL_UART_Main_changeConfig(usart->hw->regs);
    DL_UART_Main_configBaudRate(usart->hw->regs, bus_clk, baudrate);
    DL_UART_Main_enable(usart->hw->regs);
    UsartArmRxDma(usart);
    BSP_ExitCritical(primask);
    return BSP_OK;
}

uint16_t BSP_Usart_Read(BSP_Usart_t *usart, uint8_t *out, uint16_t capacity)
{
    if ((usart == NULL) || !usart->in_use || (out == NULL) || (capacity == 0U)) {
        return 0U;
    }
    uint32_t primask = BSP_EnterCritical();
    uint16_t read_cnt = BSP_UsartRxRing_Read(&usart->rx_ring, out, capacity);
    BSP_ExitCritical(primask);
    return read_cnt;
}

uint16_t BSP_Usart_Available(const BSP_Usart_t *usart)
{
    if ((usart == NULL) || !usart->in_use) {
        return 0U;
    }
    uint32_t primask = BSP_EnterCritical();
    uint16_t cnt = BSP_UsartRxRing_Count(&usart->rx_ring);
    BSP_ExitCritical(primask);
    return cnt;
}

void BSP_Usart_FlushRx(BSP_Usart_t *usart)
{
    if ((usart == NULL) || !usart->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    BSP_UsartRxRing_Reset(&usart->rx_ring);
    BSP_ExitCritical(primask);
}

void BSP_Usart_IrqHandler(BSP_UartId_e id)
{
    const BSP_UartHw_t *hw = BSP_Board_GetUartHw(id);
    if ((hw == NULL) || (hw->regs == NULL)) {
        return;
    }

    BSP_Usart_t *u = &g_usart_pool[id];
    if (!u->in_use) {
        DL_UART_Main_disableInterrupt(
            hw->regs, BSP_USART_RX_IRQ_MASK | BSP_USART_TX_IRQ_MASK);
        DL_UART_Main_clearInterruptStatus(
            hw->regs, BSP_USART_RX_IRQ_MASK | BSP_USART_TX_IRQ_MASK);
        return;
    }

    for (;;) {
        DL_UART_IIDX pending = DL_UART_Main_getPendingInterrupt(hw->regs);
        if (pending == DL_UART_IIDX_NO_INTERRUPT) {
            return;
        }

        switch (pending) {
        case DL_UART_IIDX_DMA_DONE_RX:
        case DL_UART_IIDX_RX_TIMEOUT_ERROR:
        case DL_UART_IIDX_RX:
            UsartCollectRx(u);
            break;

        case DL_UART_IIDX_DMA_DONE_TX:
            DL_DMA_disableChannel(DMA, hw->tx_dma_channel);
            if (!u->tx_state.active) {
                DL_UART_Main_disableInterrupt(
                    hw->regs, DL_UART_MAIN_INTERRUPT_DMA_DONE_TX);
                break;
            }
            if (BSP_UsartTxState_OnDataLoaded(&u->tx_state) &&
                !DL_UART_Main_isBusy(hw->regs)) {
                UsartFinishAsyncTx(u);
            }
            break;

        case DL_UART_IIDX_TX:
            if (!u->tx_state.active) {
                DL_UART_Main_disableInterrupt(
                    hw->regs, DL_UART_MAIN_INTERRUPT_TX);
                break;
            }
            while ((u->tx_index < u->tx_size) &&
                   !DL_UART_Main_isTXFIFOFull(hw->regs)) {
                DL_UART_Main_transmitData(hw->regs, u->tx_buf[u->tx_index++]);
            }
            if (u->tx_index >= u->tx_size) {
                DL_UART_Main_disableInterrupt(
                    hw->regs, DL_UART_MAIN_INTERRUPT_TX);
                if (BSP_UsartTxState_OnDataLoaded(&u->tx_state) &&
                    !DL_UART_Main_isBusy(hw->regs)) {
                    UsartFinishAsyncTx(u);
                }
            }
            break;

        case DL_UART_IIDX_EOT_DONE:
            if (!u->tx_state.active) {
                DL_UART_Main_disableInterrupt(
                    hw->regs, DL_UART_MAIN_INTERRUPT_EOT_DONE);
                break;
            }
            if (BSP_UsartTxState_OnEot(&u->tx_state)) {
                UsartFinishAsyncTx(u);
            }
            break;

        case DL_UART_IIDX_OVERRUN_ERROR:
        case DL_UART_IIDX_BREAK_ERROR:
        case DL_UART_IIDX_PARITY_ERROR:
        case DL_UART_IIDX_FRAMING_ERROR:
        case DL_UART_IIDX_NOISE_ERROR:
            u->rx_error_count++;
            if (pending == DL_UART_IIDX_OVERRUN_ERROR) {
                u->rx_overrun_count++;
            }
            UsartCollectRx(u);
            break;

        default:
            return;
        }
    }
}
