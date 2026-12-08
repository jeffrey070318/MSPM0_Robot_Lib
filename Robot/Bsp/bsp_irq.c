/**
 * @file bsp_irq.c
 * @brief 裸机中断向量统一派发入口（全部外设入口按 SysConfig 宏条件编译）。
 */
#include "bsp_fault.h"
#include "bsp_gpio.h"
#include "bsp_time.h"
#include "bsp_usart.h"

void HardFault_Handler(void);
void NMI_Handler(void);
void SysTick_Handler(void);
void GROUP1_IRQHandler(void);

void HardFault_Handler(void)
{
    BSP_Fault_Trap(BSP_FAULT_HARDFAULT);
}

void NMI_Handler(void)
{
    BSP_Fault_Trap(BSP_FAULT_NMI);
}

void SysTick_Handler(void)
{
    BSP_Time_OnSysTick();
}

#ifdef UART1_INST_IRQHandler
void UART1_INST_IRQHandler(void);
void UART1_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_1);
}
#endif

#ifdef UART2_INST_IRQHandler
void UART2_INST_IRQHandler(void);
void UART2_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_2);
}
#endif

#ifdef UART3_INST_IRQHandler
void UART3_INST_IRQHandler(void);
void UART3_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_3);
}
#endif

#if defined(__MSPM0G3519__) && defined(UART4_INST_IRQHandler)
void UART4_INST_IRQHandler(void);
void UART4_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_4);
}
#endif

#if defined(__MSPM0G3519__) && defined(UART5_INST_IRQHandler)
void UART5_INST_IRQHandler(void);
void UART5_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_5);
}
#endif

#if defined(__MSPM0G3519__) && defined(UART6_INST_IRQHandler)
void UART6_INST_IRQHandler(void);
void UART6_INST_IRQHandler(void)
{
    BSP_Usart_IrqHandler(BSP_UART_6);
}
#endif

static void DispatchGpioPort(GPIO_Regs *port)
{
    for (;;) {
        uint32_t pending = (uint32_t) DL_GPIO_getPendingInterrupt(port);
        uint32_t pin_mask = BSP_Gpio_PinMaskFromIidx(pending);
        if (pin_mask == 0U) {
            return;
        }
        BSP_Gpio_DispatchIrq(port, pin_mask);
    }
}

void GROUP1_IRQHandler(void)
{
    for (;;) {
        switch (DL_Interrupt_getPendingGroup(DL_INTERRUPT_GROUP_1)) {
        case DL_INTERRUPT_GROUP1_IIDX_GPIOA:
            DispatchGpioPort(GPIOA);
            break;
        case DL_INTERRUPT_GROUP1_IIDX_GPIOB:
            DispatchGpioPort(GPIOB);
            break;
#if defined(GPIOC) && defined(DL_INTERRUPT_GROUP1_IIDX_GPIOC)
        case DL_INTERRUPT_GROUP1_IIDX_GPIOC:
            DispatchGpioPort(GPIOC);
            break;
#endif
        default:
            return;
        }
    }
}
