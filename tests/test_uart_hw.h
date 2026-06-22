#ifndef __TEST_UART_HW_H
#define __TEST_UART_HW_H

#include "hal_uart.h"

// 测试项标志位
#define TEST_SEND       0x01    // 发送测试
#define TEST_RECEIVE    0x02    // 交互接收测试（电脑发 'Y'）
#define TEST_OTA_BULK   0x04    // OTA 大数据接收测试
#define TEST_BAUDRATE   0x08    // 波特率兼容性测试
#define TEST_LOOPBACK   0x10    // 外部回环测试（需短接 TX/RX）

// 测试项描述结构体
typedef struct {
    hal_uart_dev_t *dev;        // 被测设备指针
    const char *name;           // 设备名称（如 "USART1"）
    uint32_t flags;             // 测试项组合标志
} uart_test_item_t;

// 对指定设备执行指定测试集合
void test_uart_full(hal_uart_dev_t *dev, const char *name, uint32_t flags);

/**
 * @brief 批量测试调度器（参数化调试输出）
 * @param items       测试项数组
 * @param count       数组长度
 * @param debug_uart  当前用作 printf 输出的串口（用于恢复和切换）
 */
void run_test_suite(const uart_test_item_t *items, int count,
                    hal_uart_dev_t *debug_uart);

// 兼容旧接口：只测 USART1 常规功能（假设调试口是 HW_DEBUG_UART）
void run_all_hw_tests(void);

#endif


/*
1. 正常测试（不需要回环）
USB转TTL模块接法：

RXD → 被测串口的 TX 引脚（例如测USART1就接PA9）

TXD → 被测串口的 RX 引脚（例如测USART1就接PA10）

GND → 板子 GND

打开串口助手，115200波特率，即可看到测试输出。

2. 回环测试（必须用另一个串口当眼睛）
因为你要测的串口如果同时用于printf会干扰回环数据，所以需要另一个串口负责输出调试信息。

举例：测试USART2回环

用杜邦线短接 USART2 的 PA2 (TX) 和 PA3 (RX)

断开 USART2 上可能连接的任何外部模块（如WiFi模块的TX）

USB转TTL模块接到 USART1（PA9/PA10），用于查看测试结果

程序会自动将调试输出切换到USART1，所以你会在串口助手上看到测试结果

测试USART1回环同理：短接PA9/PA10，USB转TTL接USART2。

关键：被测串口不接电脑，电脑接另一个串口看结果。

*/
