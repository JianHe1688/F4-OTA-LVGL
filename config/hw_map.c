#include "hw_map.h"


// 实例化串口对象
static hal_uart_dev_t debug_uart = { .id = 1, .instance = USART1, .baudrate = 115200 };
static hal_uart_dev_t wifi_uart  = { .id = 2, .instance = USART2, .baudrate = 115200 };

// 对外暴露的指针
hal_uart_dev_t *HW_DEBUG_UART = &debug_uart;
hal_uart_dev_t *HW_WIFI_UART  = &wifi_uart;

void HW_Init(void) {
    hal_uart_construct(HW_DEBUG_UART);
    hal_uart_construct(HW_WIFI_UART);
}
