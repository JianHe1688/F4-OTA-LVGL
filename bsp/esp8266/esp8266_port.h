/**
 * @file    esp8266_port.h
 * @brief   ESP8266 硬件接口抽象层 (Hardware Port Layer)
 *
 * 本头文件声明了所有与底层硬件平台（MCU）直接相关的函数接口。
 * 它的核心职责是把“硬件操作”抽象成一组统一的函数原型，使得上层的
 * ESP8266 驱动（esp8266.c）不需要关心具体是哪款芯片、用的是标准库还是 HAL 库。
 *
 * 主要提供以下三类服务：
 *   1. 毫秒级时基（通过 SysTick 中断产生）
 *   2. 阻塞式毫秒延时
 *   3. UART 设备的初始化、发送和接收
 *
 * **如何移植到其他 MCU 或库？**
 * 只需要保留本头文件不变，然后新建一个对应的 .c 文件（如 esp8266_port_stm32f1.c），
 * 在里面用新平台的库函数实现本头文件中声明的所有函数即可。
 * 上层的 esp8266.c 完全不需要修改。
 */

#ifndef __ESP8266_PORT_H
#define __ESP8266_PORT_H

#include "hal_uart.h"   // 你的硬件抽象层，提供 hal_uart_dev_t 设备结构体
#include <stdint.h>     // 提供 uint8_t、uint16_t、uint32_t 等标准类型

/* ==================== 时基与延时 ==================== */

/**
 * @brief  初始化 1ms 时基。
 * @note   必须在 main() 函数早期（使用任何延时或超时功能之前）调用一次。
 *         对于 STM32F4，如果 SysTick 已在其他地方配置（如 system_stm32f4xx.c），
 *         此函数可为空，但建议保留调用以保持代码兼容性。
 */
void esp8266_port_init_tick(void);

/**
 * @brief  获取从系统上电或复位以来经过的毫秒数。
 * @return 当前毫秒计数（uint32_t 类型）。
 * @note   本计数器由 SysTick 中断驱动，每 1ms 递增一次。
 *         返回值用于计算超时和延时，约 49 天后溢出回绕，但对差值计算无影响。
 */
uint32_t esp8266_port_get_tick(void);

/**
 * @brief  阻塞式毫秒延时。
 * @param  ms  需要延时的毫秒数。
 * @note   此函数会完全占用 CPU 直到延时结束，适用于较短的确定性延时。
 *         对于长时间阻塞，请考虑使用 RTOS 的延时函数。
 */
void esp8266_port_delay_ms(uint32_t ms);

/* ==================== UART 抽象操作 ==================== */

/**
 * @brief  初始化指定的 UART 外设。
 * @param  dev  指向已构造的 hal_uart_dev_t 设备的指针。
 *              该指针由 hw_map 模块提供（如 HW_WIFI_UART），
 *              其底层实现（dev->init）将配置 GPIO、时钟、波特率等。
 */
void esp8266_port_uart_init(hal_uart_dev_t *dev);

/**
 * @brief  通过 UART 发送一个字节流。
 * @param  dev   目标 UART 设备指针。
 * @param  data  待发送数据的首地址。
 * @param  len   要发送的字节数。
 * @note   本函数内部循环调用 dev->send_byte() 逐字节发送。
 *         对于高速大数据量发送，可后续优化为 DMA 版本。
 */
void esp8266_port_uart_send(hal_uart_dev_t *dev, const uint8_t *data, uint16_t len);

/**
 * @brief  从 UART 接收数据（带超时控制）。
 * @param  dev          UART 设备指针。
 * @param  buffer       用于存放接收数据的缓冲区。
 * @param  max_len      缓冲区最大长度（最多接收多少字节）。
 * @param  timeout_ms   超时时间（单位：毫秒）。
 *                      - 0：立即返回，不等待任何数据。
 *                      - 大于 0：最多等待 timeout_ms 毫秒。
 * @return 实际接收到的字节数（0 表示未收到任何数据或超时）。
 * @note   本函数会持续读取直到发生以下三种情况之一：
 *         1. 已收到 max_len 个字节。
 *         2. 连续 timeout_ms 毫秒内没有新数据到达。
 *         3. 检测到错误（目前仅超时，未来可扩展帧错误检测）。
 */
uint16_t esp8266_port_uart_recv(hal_uart_dev_t *dev, uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms);

/**
 * @brief  毫秒计数器递增函数（由 SysTick 中断调用）。
 * @note   本函数不应被普通应用代码调用。
 *         它专门提供给 SysTick_Handler（通常位于 stm32f4xx_it.c 中），
 *         用于维持内部时钟计数。例如：
 *         @code
 *         void SysTick_Handler(void) {
 *             esp8266_port_tick_inc();
 *         }
 *         @endcode
 */
void esp8266_port_tick_inc(void);

#endif /* __ESP8266_PORT_H */
