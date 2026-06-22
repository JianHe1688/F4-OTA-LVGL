/**
 * @file hal_uart.c
 * @brief UART 硬件抽象层驱动实现
 * 
 * 该文件实现了以下核心功能：
 *   1. printf 重定向到调试串口（通过 fputc）
 *   2. STM32F4 的 GPIO 与 USART 初始化
 *   3. 字节级发送与接收（阻塞模式）
 *   4. 设备构造器，将底层函数绑定到抽象层结构体
 */

#include "hal_uart.h"
#include "stm32f4xx.h"
#include <stdio.h>

/* ================================================================
 * 1. printf 重定向：依赖注入模式
 * ================================================================ */

/**
 * @brief 静态指针，指向当前用于调试输出的 UART 设备
 * 
 * 该变量仅在 hal_uart_set_debug_uart 中被赋值，
 * 在 fputc 中被读取。使用静态全局变量实现类似“依赖注入”的效果，
 * 避免在 fputc 中硬编码特定的 UART 实例。
 */
static hal_uart_dev_t *debug_uart_ptr = NULL;

/**
 * @brief 设置调试串口设备
 * 
 * 将指定的 UART 设备注册为 printf 的输出目标。
 * 必须在首次调用 printf 之前执行，否则 fputc 会因指针为空而忽略输出。
 * 
 * @param dev 指向已完成构造的 UART 设备结构体的指针
 */
void hal_uart_set_debug_uart(hal_uart_dev_t *dev) {
    debug_uart_ptr = dev;
}

/**
 * @brief 重写 C 标准库的 fputc 函数，实现 printf 重定向
 * 
 * 当调用 printf 时，最终会逐字节调用本函数。
 * 我们将每个字符通过已注册的调试串口发送出去，从而实现“串口打印”。
 * 
 * @param ch  要输出的字符
 * @param f   输出文件流（未使用）
 * @return    始终返回原字符（即使发送失败）
 */
int fputc(int ch, FILE *f) {
    // 安全检查：确保设备指针和发送函数都已就绪
    if (debug_uart_ptr != NULL && debug_uart_ptr->send_byte != NULL) {
        debug_uart_ptr->send_byte(debug_uart_ptr, (uint8_t)ch);
    }
    return ch;
}

/* ================================================================
 * 2. STM32F4 底层硬件操作（私有函数）
 * ================================================================ */

/**
 * @brief STM32F4 的 UART 初始化函数（私有）
 * 
 * 完成以下步骤：
 *   1. 开启对应 GPIO 和 USART 的时钟
 *   2. 配置 GPIO 引脚的复用功能（PA9/PA10 为 USART1，PA2/PA3 为 USART2）
 *   3. 设置 GPIO 为复用推挽输出、上拉、50MHz 速度
 *   4. 配置 USART 参数（波特率、数据位、停止位、校验位等）
 *   5. 使能 USART 外设
 * 
 * 注意：GPIO 初始化必须在 GPIO_Init 之前完整填充结构体，
 *       否则引脚模式可能未正确配置。
 * 
 * @param dev 指向 UART 设备结构体的指针
 */
static void stm32f4_uart_init(hal_uart_dev_t *dev) {
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    // ---------- 步骤 1：开启时钟 ----------
    if (dev->instance == USART1) {
        // USART1 挂在 APB2 总线上，GPIOA 挂在 AHB1 上
        RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
    } else if (dev->instance == USART2) {
        // USART2 挂在 APB1 总线上
        RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
        RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    }

    // ---------- 步骤 2：配置引脚复用功能 ----------
    if (dev->instance == USART1) {
        // PA9 → USART1_TX, PA10 → USART1_RX
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource9, GPIO_AF_USART1);
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource10, GPIO_AF_USART1);
        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
    } else if (dev->instance == USART2) {
        // PA2 → USART2_TX, PA3 → USART2_RX
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource2, GPIO_AF_USART2);
        GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);
        GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3;
    }

    // ---------- 步骤 3：配置 GPIO 参数 ----------
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;           // 复用功能模式
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;       // 高速输出
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;          // 推挽输出
    GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_UP;           // 内部上拉
    GPIO_Init(GPIOA, &GPIO_InitStructure);                  // 执行初始化

    // ---------- 步骤 4：配置 USART 参数 ----------
    USART_InitStructure.USART_BaudRate            = dev->baudrate;           // 波特率（如 115200）
    USART_InitStructure.USART_WordLength          = USART_WordLength_8b;     // 8 位数据位
    USART_InitStructure.USART_StopBits            = USART_StopBits_1;        // 1 位停止位
    USART_InitStructure.USART_Parity              = USART_Parity_No;         // 无校验
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; // 无硬件流控
    USART_InitStructure.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;   // 全双工
    USART_Init((USART_TypeDef*)dev->instance, &USART_InitStructure);         // 初始化外设
    USART_Cmd((USART_TypeDef*)dev->instance, ENABLE);                        // 启动 USART
}

/**
 * @brief 发送一个字节（阻塞模式）
 * 
 * 等待发送缓冲区空（TXE 标志置位），然后将数据写入数据寄存器。
 * 若缓冲区一直不空（例如未初始化或时钟错误），将导致死循环。
 * 
 * @param dev  指向 UART 设备结构体的指针
 * @param data 要发送的 8 位数据
 */
static void stm32f4_uart_send(hal_uart_dev_t *dev, uint8_t data) {
    // 等待发送缓冲区空（TXE：Transmit Data Register Empty）
    while (USART_GetFlagStatus((USART_TypeDef*)dev->instance, USART_FLAG_TXE) == RESET);
    // 写入数据到发送寄存器
    USART_SendData((USART_TypeDef*)dev->instance, data);
}

/**
 * @brief 接收一个字节（阻塞模式）
 * 
 * 等待接收缓冲区非空（RXNE 标志置位），然后读取收到的数据。
 * 若无数据到来，将一直死等，导致主程序阻塞。
 * 实际项目中建议使用中断或带超时的方式接收。
 * 
 * @param dev  指向 UART 设备结构体的指针
 * @return     接收到的 8 位数据
 */
static uint8_t stm32f4_uart_receive(hal_uart_dev_t *dev) {
    // 等待接收缓冲区非空（RXNE：Read Data Register Not Empty）
    while (USART_GetFlagStatus((USART_TypeDef*)dev->instance, USART_FLAG_RXNE) == RESET);
    // 读取并返回接收到的数据
    return USART_ReceiveData((USART_TypeDef*)dev->instance);
}

/* ================================================================
 * 3. 设备构造器
 * ================================================================ */

/**
 * @brief 构造 UART 设备对象
 * 
 * 将 STM32F4 的底层实现函数绑定到抽象层结构体的函数指针上，
 * 使得上层应用可以通过统一的接口操作不同的 UART 实例。
 * 
 * 调用此函数后，设备的 init、send_byte、receive_byte 方法才可用。
 * 
 * @param dev 指向 UART 设备结构体的指针
 */
void hal_uart_construct(hal_uart_dev_t *dev) {
    dev->init         = stm32f4_uart_init;      // 绑定初始化函数
    dev->send_byte    = stm32f4_uart_send;      // 绑定发送函数
    dev->receive_byte = stm32f4_uart_receive;   // 绑定接收函数
}
void hal_uart_switch_debug_uart(hal_uart_dev_t *dev) {
    hal_uart_set_debug_uart(dev);
}


/*	函数方法的实现
私有函数:--只能通过该设备调用
	配置寄存器
	实现硬件级别的功能--发送和接收一个字节

动态调整:公共接口或者依赖注入(解决无参的函数)
	使用依赖注入+公共接口实现串口打印动态调整
	绑定私有的收发函数到结构体	
*/
