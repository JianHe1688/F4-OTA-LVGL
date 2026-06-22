#include "stm32f4xx.h"
#include "misc.h"
#include <stdio.h>
#include "hw_map.h"
#include "test_uart_hw.h"
#include "test_esp8266.h"
#include "esp8266.h"

int main(void)
{
    /* 中断优先级分组 */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    /* 硬件底层初始化 */
    HW_Init();

    hal_uart_set_debug_uart(HW_DEBUG_UART);
    HW_DEBUG_UART->init(HW_DEBUG_UART);
    HW_WIFI_UART->init(HW_WIFI_UART);

    /* 配置 ESP8266 测试参数 */
    esp8266_test_config_t esp_config = {
        .dev        = HW_WIFI_UART,
        .ssid       = "test",
        .password   = "12345678",
        .test_host  = "10.217.85.23",
        .test_port  = 8080,
        .http_url   = "http://10.217.85.23:8080/Project.bin"
    };

    /* 启动测试（该函数内部有 while(1)，不会返回） */
    test_esp8266_full(&esp_config);

    while (1) {
        /* 永远不会到达 */
    }
}
