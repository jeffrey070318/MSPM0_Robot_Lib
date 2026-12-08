/**
 * @file bsp_usart.h
 * @brief 静态对象池三路全异步串口驱动（DMA/IT 发送 + DMA/超时环形接收）。
 */
#ifndef BSP_USART_H
#define BSP_USART_H

#include "bsp_board.h"
#include "bsp_usart_state.h"

#define BSP_USART_RX_DMA_CHUNK   64U
#define BSP_USART_RX_RING_SIZE   256U
#define BSP_USART_TX_BUF_SIZE    128U
#define BSP_USART_BLOCK_TIMEOUT_US 20000U

typedef enum {
    BSP_UART_TX_BLOCKING = 0,
    BSP_UART_TX_IT,
    BSP_UART_TX_DMA,
} BSP_UartTxMode_e;

typedef void (*BSP_UartCallback_t)(void *context);

typedef struct {
    BSP_UartId_e id;
    uint16_t rx_chunk_size;      /* 0 时使用默认值 BSP_USART_RX_DMA_CHUNK */
    BSP_UartCallback_t rx_cb;    /* 中断上下文轻通知，可为 NULL */
    BSP_UartCallback_t tx_done_cb;
    void *cb_context;
} BSP_UsartConfig_t;

typedef struct {
    const BSP_UartHw_t *hw;
    BSP_UartId_e id;
    uint16_t rx_chunk_size;
    BSP_UartCallback_t rx_cb;
    BSP_UartCallback_t tx_done_cb;
    void *cb_context;

    uint8_t rx_dma_buf[BSP_USART_RX_DMA_CHUNK];
    uint8_t rx_ring_buf[BSP_USART_RX_RING_SIZE];
    BSP_UsartRxRing_t rx_ring;

    uint8_t tx_buf[BSP_USART_TX_BUF_SIZE];
    volatile uint16_t tx_size;
    volatile uint16_t tx_index;
    volatile bool tx_busy;
    BSP_UsartTxState_t tx_state;

    volatile uint32_t rx_error_count;
    volatile uint32_t rx_overrun_count;
    bool in_use;
} BSP_Usart_t;

BSP_Usart_t *BSP_Usart_Register(const BSP_UsartConfig_t *config);
BSP_Usart_t *BSP_Usart_Get(BSP_UartId_e id);
void BSP_Usart_Unregister(BSP_Usart_t *usart);

/* 发送数据；异步模式数据会拷贝进内部 tx_buf，单次不超过 BSP_USART_TX_BUF_SIZE。 */
BSP_Status_e BSP_Usart_Send(BSP_Usart_t *usart, const uint8_t *data,
    uint16_t size, BSP_UartTxMode_e mode);
/* 运行时动态修改波特率（需确保当前无正在进行的发送事务）。 */
BSP_Status_e BSP_Usart_SetBaudrate(BSP_Usart_t *usart, uint32_t baudrate);
bool BSP_Usart_IsTxReady(const BSP_Usart_t *usart);

/* 从内部环形缓冲读取当前已收到的字节，返回实际读取长度。 */
uint16_t BSP_Usart_Read(BSP_Usart_t *usart, uint8_t *out, uint16_t capacity);
uint16_t BSP_Usart_Available(const BSP_Usart_t *usart);
void BSP_Usart_FlushRx(BSP_Usart_t *usart);

/* 由 bsp_irq.c 中的各 UART 中断服务函数调用。 */
void BSP_Usart_IrqHandler(BSP_UartId_e id);

#endif
