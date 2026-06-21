#ifndef __HAL_UART_H
#define __HAL_UART_H


#include "stm32f4xx_rcc.h"
#include "stm32f4xx_gpio.h"
#include "stm32f4xx_usart.h"
#include <stdio.h>
#include <stdint.h>


// 1. 结构体定义在前
typedef struct hal_uart_dev {
    uint8_t id;
    void *instance; 
    uint32_t baudrate;
    void (*init)(struct hal_uart_dev *dev);
    void (*send_byte)(struct hal_uart_dev *dev, uint8_t data);
    uint8_t (*receive_byte)(struct hal_uart_dev *dev);
} hal_uart_dev_t;

// 2. 构造函数声明在后
void hal_uart_construct(hal_uart_dev_t *dev);
// 增加这一行声明
void hal_uart_set_debug_uart(hal_uart_dev_t *dev);

#endif
