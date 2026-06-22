/**
 * @file hw_map.c
 * @brief 硬件设备实例化与映射
 * 
 * 该文件负责定义项目中实际使用的硬件设备实例（如串口），
 * 并将这些实例通过全局指针暴露给上层应用使用。
 */

#include "hw_map.h"

/**
 * @brief 调试串口设备实例（静态，仅本文件可见）
 * 
 * 该设备绑定到 STM32 的 USART1 外设，波特率 115200。
 * 用于 printf 输出和调试信息打印。
 */
static hal_uart_dev_t debug_uart = {
    .id        = 1,          // 设备编号，1 代表 USART1
    .instance  = USART1,     // 指向 STM32 USART1 外设基址
    .baudrate  = 115200      // 通信波特率
};

/**
 * @brief WiFi 模块串口设备实例（静态，仅本文件可见）
 * 
 * 该设备绑定到 STM32 的 USART2 外设，波特率 115200。
 * 用于与外部 WiFi 模块（如 ESP8266）通信。
 */
static hal_uart_dev_t wifi_uart = {
    .id        = 2,          // 设备编号，2 代表 USART2
    .instance  = USART2,     // 指向 STM32 USART2 外设基址
    .baudrate  = 115200      // 通信波特率
};

/**
 * @brief 全局调试串口指针
 * 
 * 指向内部定义的 debug_uart 实例，供整个工程通过 HW_DEBUG_UART 名称访问。
 * 例如：HW_DEBUG_UART->send_byte(...)
 */
hal_uart_dev_t *HW_DEBUG_UART = &debug_uart;

/**
 * @brief 全局 WiFi 串口指针
 * 
 * 指向内部定义的 wifi_uart 实例，供整个工程通过 HW_WIFI_UART 名称访问。
 * 例如：HW_WIFI_UART->receive_byte(...)
 */
hal_uart_dev_t *HW_WIFI_UART  = &wifi_uart;

/**
 * @brief 硬件抽象层初始化函数
 * 
 * 调用 hal_uart_construct 完成每个 UART 设备的方法绑定。
 * 将 STM32 具体的 GPIO/USART 操作函数注册到设备结构体的函数指针中。
 * 
 * 该函数必须在系统启动时（如 main 函数开头）被调用一次。
 */
void HW_Init(void) {
    // 为调试串口绑定 init、send_byte、receive_byte 等方法
    hal_uart_construct(HW_DEBUG_UART);
    
    // 为 WiFi 串口绑定同样的方法（使用相同的底层驱动）
    hal_uart_construct(HW_WIFI_UART);
}
/*
实例化对象,并且提供指向对象的指针,以及初始化函数,只是负责实例化对象和绑定好方法,初始化由设备来控制
*/
