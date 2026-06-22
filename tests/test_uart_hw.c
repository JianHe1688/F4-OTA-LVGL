#include "test_uart_hw.h"
#include "hw_map.h"          // 提供 HW_DEBUG_UART, HW_WIFI_UART
#include "stm32f4xx.h"
#include <stdio.h>
#include <inttypes.h>

// 本地解决 hal_uart_switch_debug_uart 声明
extern void hal_uart_set_debug_uart(hal_uart_dev_t *dev);
#define hal_uart_switch_debug_uart(dev)  hal_uart_set_debug_uart(dev)

// 断言宏
#define CHECK(cond, name) \
    do { \
        if (cond) printf("[PASS] %s\r\n", name); \
        else printf("[FAIL] %s (Line:%d)\r\n", name, __LINE__); \
    } while(0)

// ---------- 工具函数 ----------
static int uart_receive_timeout(hal_uart_dev_t *dev, uint8_t *data, uint32_t loops) {
    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    while (loops--) {
        if (uart->SR & USART_FLAG_RXNE) {
            *data = (uint8_t)uart->DR;
            return 1;
        }
    }
    return 0;
}

static void flush_rx(hal_uart_dev_t *dev) {
    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    uint32_t t = 200000;
    while (uart->SR & USART_FLAG_RXNE) {
        (void)uart->DR;
        if (--t == 0) break;
    }
}

/**
 * @brief 从已知的两个串口中选一个非 dut 且已初始化的作为备用调试输出
 * @param dut 被测设备（不能用作调试输出）
 * @return 备用设备指针，找不到返回 NULL
 */
static hal_uart_dev_t *find_alternative_debug(hal_uart_dev_t *dut) {
    if (HW_DEBUG_UART != NULL && HW_DEBUG_UART != dut && HW_DEBUG_UART->init != NULL)
        return HW_DEBUG_UART;
    if (HW_WIFI_UART != NULL && HW_WIFI_UART != dut && HW_WIFI_UART->init != NULL)
        return HW_WIFI_UART;
    return NULL;
}

// ---------- 测试函数（与之前完全相同，省略重复注释）----------
static void test_send(hal_uart_dev_t *dev, const char *name) {
    printf("\r\n[发送测试] %s\r\n", name);
    dev->send_byte(dev, 'T');
    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    while ((uart->SR & USART_FLAG_TC) == 0);
    printf("[PASS] 字符T已发出\r\n");
}


static void test_receive(hal_uart_dev_t *dev, const char *name) {
    printf("\r\n========================================\r\n");
    printf("[接收测试] %s\r\n", name);
    printf("请在 10 秒内在串口助手发送大写字母 'Y'\r\n");
    printf("========================================\r\n");

    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    while ((uart->SR & USART_FLAG_TC) == 0);
    for (volatile int i = 0; i < 100000; i++);   // 等待提示发完
    flush_rx(dev);

    uint8_t c;
    // 超时循环扩大到约 10 秒（根据主频微调）
    if (uart_receive_timeout(dev, &c, 120000000)) {
        printf("收到: %c (0x%02X)\r\n", c, c);
        if (c == 'Y') {
            printf("[PASS] 接收测试通过\r\n");
        } else {
            printf("[WARN] 收到但不是 'Y'，请重试\r\n");
        }
    } else {
        printf("[FAIL] 接收超时，未收到 'Y'\r\n");
    }
}


static void test_ota(hal_uart_dev_t *dev, const char *name) {
    printf("\r\n[OTA接收测试] %s\r\n", name);
    printf("请在30秒内发送递增数据文件...\r\n");
    printf("===== RESULT_START =====\r\n");

    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    while ((uart->SR & USART_FLAG_TC) == 0);
    flush_rx(dev);

    uint32_t total = 0, errors = 0;
    uint8_t expected = 0x00;
    uint32_t timeout = 30000000;

    while (timeout--) {
        if (uart->SR & USART_FLAG_RXNE) {
            uint8_t rx = (uint8_t)uart->DR;
            if (rx != expected) errors++;
            expected++;
            total++;
            timeout = 30000000;
        }
    }

    printf("\r\n总字节:%" PRIu32 "  错误:%" PRIu32 "\r\n", total, errors);
    if (total > 0 && errors == 0) printf("[PASS]\r\n");
    else if (total == 0) printf("[FAIL] 未收到数据\r\n");
    else printf("[FAIL] 有错误\r\n");
}

static void test_baud(hal_uart_dev_t *dev, const char *name) {
    printf("\r\n[波特率测试] %s\r\n", name);
    uint32_t rates[] = {9600, 38400, 115200, 921600};
    for (int i = 0; i < 4; i++) {
        dev->baudrate = rates[i];
        dev->init(dev);
        dev->send_byte(dev, 0xA5);
        volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
        while ((uart->SR & USART_FLAG_TC) == 0);
        printf("  %u bps OK\r\n", (unsigned)rates[i]);
    }
    dev->baudrate = 115200;
    dev->init(dev);
    printf("[PASS]\r\n");
}

static void test_loopback(hal_uart_dev_t *dev, const char *name) {
    printf("\r\n[回环测试] %s\r\n", name);
    printf("请确认TX/RX短接且外部TXD已断开\r\n");

    volatile USART_TypeDef *uart = (volatile USART_TypeDef *)dev->instance;
    while ((uart->SR & USART_FLAG_TC) == 0);
    for (volatile int i = 0; i < 10000; i++);
    flush_rx(dev);

    uint8_t pattern[] = {0x55, 0xAA, 0x00, 0xFF, 0x33, 0xCC};
    int err = 0;
    for (int i = 0; i < sizeof(pattern); i++) {
        dev->send_byte(dev, pattern[i]);
        uint32_t t = 2000000;
        while ((uart->SR & USART_FLAG_RXNE) == 0 && --t);
        if (t == 0) { printf("[FAIL] 超时\r\n"); return; }
        uint8_t rx = (uint8_t)uart->DR;
        if (rx != pattern[i]) err++;
    }
    if (err) printf("[FAIL] %d个字节错\r\n", err);
    else printf("[PASS] 全匹配\r\n");
}

// 对指定设备执行指定测试组合
void test_uart_full(hal_uart_dev_t *dev, const char *name, uint32_t flags) {
    printf("\r\n==== %s 硬件自检 ====\r\n", name);
    CHECK(dev != NULL, "设备指针");
    CHECK(dev->init != NULL, "方法绑定");
    if (flags & TEST_RECEIVE)  test_receive(dev, name);
    if (flags & TEST_SEND)     test_send(dev, name);
    if (flags & TEST_OTA_BULK) test_ota(dev, name);
    if (flags & TEST_BAUDRATE) test_baud(dev, name);
    if (flags & TEST_LOOPBACK) test_loopback(dev, name);

    printf("==== %s 自检结束 ====\r\n\r\n", name);
}

/**
 * @brief 批量测试调度器（参数化调试输出）
 * @param items       测试项数组
 * @param count       数组长度
 * @param debug_uart  当前监视用的串口（printf 输出），回环测试时会自动切换
 */
void run_test_suite(const uart_test_item_t *items, int count,
                    hal_uart_dev_t *debug_uart) {
    printf("\r\n===== 开始测试套件 =====\r\n");
    for (int i = 0; i < count; i++) {
        hal_uart_dev_t *dut = items[i].dev;
        if (!dut->init) continue;

        // 如果包含回环测试，需要将调试输出切到另一个串口，避免 printf 干扰 RX
        if (items[i].flags & TEST_LOOPBACK) {
            hal_uart_dev_t *alt = find_alternative_debug(dut);
            if (alt != NULL) {
                printf("[提示] 回环测试期间，调试输出临时切换到备用串口\r\n");
                hal_uart_switch_debug_uart(alt);
            } else {
                printf("[警告] 无可用备用串口，回环测试将缺少结果输出\r\n");
                // 仍然执行测试，但 printf 会干扰（或禁用输出）
                hal_uart_switch_debug_uart(NULL);
            }
        }

        test_uart_full(dut, items[i].name, items[i].flags);

        // 恢复默认调试输出
        hal_uart_switch_debug_uart(debug_uart);
    }
    printf("===== 全部完成 =====\r\n");
}

// 兼容旧接口
void run_all_hw_tests(void) {
    run_test_suite(NULL, 0, HW_DEBUG_UART);  // 不会用到，直接调用新函数即可
}
