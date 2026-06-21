#include "hal_uart.h"
#include "stm32f4xx.h"
#include <stdio.h>

/* 私有变量：用于 fputc 实现依赖注入 */
static hal_uart_dev_t *debug_uart_ptr = NULL;

void hal_uart_set_debug_uart(hal_uart_dev_t *dev) {
    debug_uart_ptr = dev;
}

int fputc(int ch, FILE *f) {
    if (debug_uart_ptr != NULL && debug_uart_ptr->send_byte != NULL) {
        debug_uart_ptr->send_byte(debug_uart_ptr, (uint8_t)ch);
    }
    return ch;
}

static void stm32f4_uart_init(hal_uart_dev_t *dev) {
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    // 1. 开启时钟
    if (dev->instance == USART1) {
        RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
    } else if (dev->instance == USART2) {
        RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    }

    // 2. 配置引脚复用功能
    if (dev->instance == USART1) {
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);
        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    } else if (dev->instance == USART2) {
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_USART2);
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);
        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3;
    }

    // 3. 填充 GPIO 参数（务必在 GPIO_Init 之前）
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 4. 配置 USART
    USART_InitStructure.USART_BaudRate = dev->baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init((USART_TypeDef*)dev->instance, &USART_InitStructure);
    USART_Cmd((USART_TypeDef*)dev->instance, ENABLE);
}

static void stm32f4_uart_send(hal_uart_dev_t *dev, uint8_t data) {
    while(USART_GetFlagStatus((USART_TypeDef*)dev->instance, USART_FLAG_TXE) == RESET);
    USART_SendData((USART_TypeDef*)dev->instance, data);
}

static uint8_t stm32f4_uart_receive(hal_uart_dev_t *dev) {
    while(USART_GetFlagStatus((USART_TypeDef*)dev->instance, USART_FLAG_RXNE) == RESET);
    return USART_ReceiveData((USART_TypeDef*)dev->instance);
}

void hal_uart_construct(hal_uart_dev_t *dev) {
    dev->init = stm32f4_uart_init;
    dev->send_byte = stm32f4_uart_send;
    dev->receive_byte = stm32f4_uart_receive;
}
