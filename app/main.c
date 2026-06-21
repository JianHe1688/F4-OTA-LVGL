#include "stm32f4xx.h"
#include "misc.h"            // NVIC 优先级分组配置
#include <stdio.h>           // printf 支持
#include "hw_map.h"          // 硬件设备实例化与映射
#include "test_hw.h"         // 硬件自测试函数

int main(void)
{
    /* 第一步：配置中断优先级分组为 2 位抢占 + 2 位响应 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    
    /* 第二步：硬件设备构造
     * HW_Init() 会初始化 HW_DEBUG_UART 和 HW_WIFI_UART 两个设备结构体，
     * 并将 STM32 的底层驱动函数绑定到对应的函数指针上。
     */
    HW_Init(); //绑定底层方法---构建设备的控制面板
    
    /* 第三步：将调试 UART 注入 printf 系统
     * 必须先调用此函数设置调试通道，因为后续的 printf 会依赖这个指针。
     * 如果不设置，fputc 将找不到输出设备，printf 输出会被忽略。
     */
    hal_uart_set_debug_uart(HW_DEBUG_UART);//依赖注入--手动指定方便更换
    
    /* 第四步：真正初始化硬件
     * 调用该设备的 init 方法，完成：
     *   1. 使能 GPIO 和 USART 时钟
     *   2. 配置复用功能 (PA9/PA10 为 USART1)
     *   3. 设置波特率、数据位、停止位等参数
     *   4. 启动 USART 外设
     */
    HW_DEBUG_UART->init(HW_DEBUG_UART);//配置寄存器
    HW_WIFI_UART->init(HW_WIFI_UART);
    /* 第五步：运行硬件自检测试
     * 该测试会检查调试串口的发送功能（发送字符 'T' 并检测 TC 标志），
     * 并将结果通过 printf 反馈给串口助手。
     */
	 
    hal_uart_dev_t *monitor_uart = HW_DEBUG_UART;  // 现在用 USART2 监视
    hal_uart_set_debug_uart(monitor_uart);


/*
#define TEST_SEND       0x01    // 发送测试
#define TEST_RECEIVE    0x02    // 交互接收测试（电脑发 'Y'）
#define TEST_OTA_BULK   0x04    // OTA 大数据接收测试()
#define TEST_BAUDRATE   0x08    // 波特率兼容性测试
#define TEST_LOOPBACK   0x10    // 外部回环测试（需短接 TX/RX）
*/
    // 定义测试计划
    uart_test_item_t plan[] = {
        // 测试 USART1（发送、接收、OTA、波特率）
        { HW_DEBUG_UART, "USART1",TEST_SEND },
        // 测试 USART2 回环（需短接 PA2/PA3，断开外部 TXD）
        { HW_WIFI_UART,  "USART2",TEST_LOOPBACK}
    };

    // 运行测试套件，传入监视串口
    run_test_suite(plan, sizeof(plan)/sizeof(plan[0]), monitor_uart);

    // 回显模式
    printf("回显模式...\r\n");
    while (1) {
        uint8_t c1 = HW_DEBUG_UART->receive_byte(HW_DEBUG_UART);
        HW_DEBUG_UART->send_byte(HW_DEBUG_UART, c1);
		
//		uint8_t c2 = HW_WIFI_UART->receive_byte(HW_WIFI_UART);
//        HW_WIFI_UART->send_byte(HW_WIFI_UART, c2);
    }

	
 }
