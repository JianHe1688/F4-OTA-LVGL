/**
 * @file    esp8266_port.c
 * @brief   ESP8266 硬件接口层实现（基于 STM32 标准外设库）
 *
 * 本文件负责所有与硬件直接交互的操作，包括：
 * - 毫秒时基生成（SysTick）
 * - UART 发送/接收
 * - 毫秒级延时
 *
 * 所有函数均通过 esp8266_port.h 中的抽象声明对外暴露，
 * 保证上层驱动与具体 MCU 无关。
 */

#include "esp8266_port.h"   /* 包含自己的接口声明，确保函数原型一致 */
#include "stm32f4xx.h"      /* 包含 STM32 标准外设库头文件，用于寄存器操作 */

/* ---------------------------------------------------------------
 * 全局 1ms 计数器，用于实现所有超时和延时功能。
 * 使用 esp_tick_ms 命名，避免与系统文件中的 sys_tick 重名。
 * volatile 告知编译器该变量可能被中断修改，禁止缓存优化。
 * static 限制作用域仅在本文件内，防止外部直接修改。
 * --------------------------------------------------------------- */
static volatile uint32_t esp_tick_ms = 0;

/**
 * @brief 由 SysTick 中断服务函数调用的递增函数。
 *
 * 每次 SysTick 中断（1ms）时调用本函数，使 esp_tick_ms 加 1。
 * 因为 SysTick_Handler 可能位于 stm32f4xx_it.c 中且已被占用，
 * 这里不直接定义中断函数，而是提供此接口供用户调用。
 */
void esp8266_port_tick_inc(void) {
    esp_tick_ms++;          // 每 1ms 递增，为延时和超时提供时间基准
}

/**
 * @brief 初始化时基（空函数，仅用于将来扩展）。
 *
 * 在典型的 STM32 工程中，SysTick 已在 system_stm32f4xx.c 或 main()
 * 中初始化。本函数预留，但在当前实现中不重复配置 SysTick。
 */
void esp8266_port_init_tick(void) {
	SysTick_Config(SystemCoreClock / 1000);  // 开启 1ms 中断
    // SysTick 已由系统初始化，此处不做额外配置。
    // 如果需要独立时基，可在此处调用 SysTick_Config()。
}

/**
 * @brief 获取从上电开始的毫秒计数值。
 * @return 当前毫秒数（uint32_t 类型，约 49 天后溢出，对超时计算无影响）。
 */
uint32_t esp8266_port_get_tick(void) {
    return esp_tick_ms;     // 直接返回全局计数器值
}

/**
 * @brief 阻塞式毫秒延时。
 * @param ms 要延时的毫秒数。
 *
 * 循环等待直到当前计数值与起始值之差达到 ms。
 * 注意：本延时函数在延时期间会完全占用 CPU，适用于非临界短延时。
 */
void esp8266_port_delay_ms(uint32_t ms) {
    uint32_t start = esp_tick_ms;               // 记录开始时刻
    while ((esp_tick_ms - start) < ms);         // 等待差值达到延时长度
}

/**
 * @brief 初始化 ESP8266 使用的 UART 外设。
 * @param dev 指向 hal_uart_dev_t 设备的指针。
 *
 * 调用底层驱动提供的初始化函数，完成 GPIO 复用、时钟使能、
 * 波特率设置等。
 */
void esp8266_port_uart_init(hal_uart_dev_t *dev) {
    if (dev && dev->init) {     // 检查设备指针和 init 方法是否有效
        dev->init(dev);         // 调用底层具体实现（如 stm32f4_uart_init）
    }
}

/**
 * @brief 通过 UART 发送指定长度的字节流。
 * @param dev   UART 设备指针。
 * @param data  待发送数据缓冲区。
 * @param len   发送字节数。
 *
 * 循环调用单字节发送函数 send_byte。
 * 在数据量较大时，可优化为 DMA 传输以提高效率。
 */
void esp8266_port_uart_send(hal_uart_dev_t *dev, const uint8_t *data, uint16_t len) {
    if (!dev || !dev->send_byte) return;        // 空指针检查，避免崩溃
    for (uint16_t i = 0; i < len; i++) {
        dev->send_byte(dev, data[i]);           // 逐字节发送
    }
}

/**
 * @brief 从 UART 接收数据，带有超时控制。
 * @param dev        UART 设备指针。
 * @param buffer     接收缓冲区。
 * @param max_len    最大接收字节数。
 * @param timeout_ms 超时时间（毫秒），0 表示不等待立即返回。
 * @return 实际接收到的字节数。
 *
 * 通过轮询 RXNE 标志接收数据，每收到一个字节重置超时计时。
 * 使用 volatile 指针确保每次读取寄存器的真实值。
 */
uint16_t esp8266_port_uart_recv(hal_uart_dev_t *dev, uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms) {
    if (!dev || !buffer || max_len == 0) return 0;  // 参数合法性检查

    /* 将实例指针转为 USART 外设结构体指针，volatile 确保每次读取寄存器 */
    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    uint16_t count = 0;                             // 已接收字节计数
    uint32_t start_tick = esp8266_port_get_tick();  // 记录开始时间

    while (count < max_len) {
        /* 检查接收数据寄存器非空标志（RXNE） */
        if (USART_GetFlagStatus((USART_TypeDef *)uart, USART_FLAG_RXNE) != RESET) {
            buffer[count++] = (uint8_t)USART_ReceiveData((USART_TypeDef *)uart); // 读取并存储数据
            start_tick = esp8266_port_get_tick();   // 收到数据后重置超时起点，允许等待下一个字节
        } else {
            /* 如果没有数据，判断是否已超过设定的超时时间 */
            if (timeout_ms > 0 && (esp8266_port_get_tick() - start_tick) >= timeout_ms) {
                break;                              // 超时退出循环
            }
        }
    }
    return count;                                   // 返回实际收到的字节数
}
