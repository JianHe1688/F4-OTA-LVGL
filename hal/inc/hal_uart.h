#ifndef __HAL_UART_H
#define __HAL_UART_H

/* 包含必要的 STM32 标准外设库头文件 */
#include "stm32f4xx_rcc.h"      // 时钟控制
#include "stm32f4xx_gpio.h"     // GPIO 配置
#include "stm32f4xx_usart.h"    // USART 外设
#include <stdio.h>              // 标准输入输出（用于 printf）
#include <stdint.h>             // 标准整数类型定义

/**
 * @brief UART 设备结构体
 * 封装一个 UART 外设的所有属性和操作方法，形成面向对象风格的设备模型。
 */
typedef struct hal_uart_dev {//原名
    uint8_t id;                   /**< 设备编号（如 1 表示 USART1） */
    void *instance;               /**< 指向 STM32 USART 外设基地址的指针（如 USART1） */
    uint32_t baudrate;            /**< 通信波特率（如 115200） */

    /**
     * @brief 初始化函数指针
     * 负责使能时钟、配置 GPIO 复用、配置 USART 参数并启动外设
     */
    void (*init)(struct hal_uart_dev *dev);

    /**
     * @brief 发送一个字节的函数指针
     * @param dev 指向设备结构体的指针
     * @param data 要发送的 8 位数据
     */
    void (*send_byte)(struct hal_uart_dev *dev, uint8_t data);

    /**
     * @brief 接收一个字节的函数指针（阻塞模式）
     * @param dev 指向设备结构体的指针
     * @return 接收到的 8 位数据
     */
    uint8_t (*receive_byte)(struct hal_uart_dev *dev);
} hal_uart_dev_t;//别名

/**
 * @brief 构造 UART 设备对象
 * 将 STM32 底层实现的函数绑定到设备结构体的函数指针上。
 * @param dev 指向设备结构体的指针
 */
void hal_uart_construct(hal_uart_dev_t *dev);

/**
 * @brief 设置调试用的 UART 设备
 * 将指定的 UART 设备注册为 printf 的输出通道。
 * 该函数必须在调用 printf 之前执行，否则 fputc 会因为找不到设备而忽略输出。
 * @param dev 指向已构造完成的 UART 设备结构体的指针
 */
void hal_uart_set_debug_uart(hal_uart_dev_t *dev);

// 在 hal_uart.h 中添加
void hal_uart_switch_debug_uart(hal_uart_dev_t *dev);

#endif /* __HAL_UART_H */



/*
	给map提供构造对象的方法
	--结构体类型的设备控制面板图纸---实例化对象
	--将底层私有的方法绑定到map实例化的对象的控制面板上--绑定方法
	--动态调整串口打印的调试串口


*/
