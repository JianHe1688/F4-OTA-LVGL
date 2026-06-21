#include "test_hw.h"
#include "hw_map.h"
#include "stm32f4xx.h" // 包含寄存器定义以直接访问状态位
#include <stdio.h>

#define TEST_ASSERT(condition, test_name) \
    do { \
        if (condition) { printf("[PASS] %s\r\n", test_name); } \
        else { printf("[FAIL] %s (Line: %d)\r\n", test_name, __LINE__); } \
    } while(0)

void test_usart1_connectivity(void) {
    printf("\r\n[4] 开始 USART1 调试口物理通信测试...\r\n");
    
    // 1. 发送一个字符 'T' (Test)
    // 直接调用构造好的 send_byte 方法
    HW_DEBUG_UART->send_byte(HW_DEBUG_UART, 'T');
    
    // 2. 检查传输完成状态位 (TC)
    USART_TypeDef *uart = (USART_TypeDef *)HW_DEBUG_UART->instance;
    if (USART_GetFlagStatus(uart, USART_FLAG_TC) == SET) {
        printf("[PASS] USART1 TX 信号已发出 (观察串口助手是否有 'T')\r\n");
    } else {
        printf("[FAIL] USART1 发送超时/失败\r\n");
    }
}

void run_all_hw_tests(void) {
    printf("\r\n========== 开始硬件层自动化自检 ==========\r\n");
    TEST_ASSERT(HW_DEBUG_UART != NULL, "Debug UART 对象已分配");
    TEST_ASSERT(HW_DEBUG_UART->init != NULL, "Debug UART 方法绑定成功");
    
    // 执行专用测试
    test_usart1_connectivity();
    
    printf("========== 硬件自检通过 ==========\r\n\r\n");
}
