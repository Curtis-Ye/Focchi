#include "init.h"

void Sys_init(void)
{
    MX_GPIO_Init();
    MX_DMA_Init();
    MX_CAN_Init();
    MX_I2C1_Init();
    MX_TIM1_Init();
    MX_USART2_UART_Init();
    MX_TIM3_Init();
    MX_ADC1_Init();
    MX_I2C2_Init();
    MX_TIM2_Init();
    MX_USB_PCD_Init();
    position_control_init();
    velocity_control_init();
}
