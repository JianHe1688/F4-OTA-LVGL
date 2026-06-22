#ifndef __TEST_ESP8266_H
#define __TEST_ESP8266_H

#include "hal_uart.h"

/**
 * @brief ESP8266 测试配置
 */
typedef struct {
    hal_uart_dev_t *dev;        // 使用的 UART 设备（如 HW_WIFI_UART）
    const char *ssid;           // WiFi 热点名称（可为 NULL，跳过 WiFi 连接测试）
    const char *password;       // WiFi 密码
    const char *test_host;      // TCP 连接测试的目标主机（如 "www.example.com"）
    uint16_t test_port;         // TCP 测试端口
    const char *http_url;       // HTTP 下载测试的完整 URL（可为 NULL，跳过下载测试）
} esp8266_test_config_t;

/**
 * @brief 运行 ESP8266 完整自检（根据 config 选择测试项）
 * @param config 测试配置指针
 */
void test_esp8266_full(const esp8266_test_config_t *config);

#endif
