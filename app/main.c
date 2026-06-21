#include "stm32f4xx.h"
#include "misc.h"
#include <stdio.h>
#include "hal_uart.h"
#include "hw_map.h"
#include "test_hw.h"
int main(void) {
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    
    HW_Init(); 
    
    // 必须先注入再初始化，否则 fputc 会调用空指针
    hal_uart_set_debug_uart(HW_DEBUG_UART);
    
    // 初始化 USART1
    HW_DEBUG_UART->init(HW_DEBUG_UART);
    
    // 运行测试
    run_all_hw_tests();
    
    printf("测试完毕，现在输入什么我就回显什么...\r\n");

    while (1) {
        // 这里的逻辑依然可以测试 USART1 接收
        uint8_t rx_data = HW_DEBUG_UART->receive_byte(HW_DEBUG_UART);
        HW_DEBUG_UART->send_byte(HW_DEBUG_UART, rx_data);
    }
}
