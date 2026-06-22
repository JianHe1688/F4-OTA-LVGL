/**
 * @file test_esp8266.c
 * @brief ESP8266 HTTP 下载测试（精准提取 +IPD 有效载荷）
 */

#include "test_esp8266.h"
#include "esp8266.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define TEST_ASSERT(cond, msg) \
    do { \
        if (cond) printf("[PASS] %s\r\n", msg); \
        else printf("[FAIL] %s (Line:%d)\r\n", msg, __LINE__); \
    } while(0)

static void esp8266_test_delay_ms(uint32_t ms) {
    esp8266_port_delay_ms(ms);
}

static void esp8266_test_uart_puts(const char *str) {
    printf("%s", str);
    fflush(stdout);
}

static int extract_content_length(const char *header) {
    const char *cl = strstr(header, "Content-Length:");
    if (!cl) return -1;
    cl += 15;
    while (*cl == ' ' || *cl == '\t') cl++;
    return atoi(cl);
}

static int is_http_ok(const char *header) {
    return strstr(header, "200 OK") != NULL;
}

static void print_hex_preview(const uint8_t *data, uint32_t len) {
    printf("文件开头 (hex): ");
    for (uint32_t i = 0; i < len && i < 32; i++) {
        printf("%02X ", data[i]);
    }
    printf("\r\n");
}

/**
 * @brief 精准提取 IPD 载荷 (状态机模式)
 * 忽略所有 \r\n、CLOSED 等 AT 指令残留，严格按照 +IPD 声明的长度拷贝二进制数据
 */
static uint32_t extract_ipd_payload(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_size) {
    uint32_t out = 0;
    uint32_t i = 0;

    while (i < src_len) {
        // 寻找下一个 "+IPD,"
        if (i + 5 <= src_len && src[i] == '+' && src[i+1] == 'I' && src[i+2] == 'P' && src[i+3] == 'D' && src[i+4] == ',') {
            i += 5;
            uint32_t data_len = 0;
            
            // 解析本次包的数据长度
            while (i < src_len && src[i] >= '0' && src[i] <= '9') {
                data_len = data_len * 10 + (src[i] - '0');
                i++;
            }
            
            if (i < src_len && src[i] == ':') {
                i++; // 跳过 ':'

                // 拷贝 data_len 字节的纯净数据
                uint32_t copy_len = data_len;
                if (i + copy_len > src_len) {
                    copy_len = src_len - i; // 防止原始缓冲区尾部被截断
                }

                for (uint32_t j = 0; j < copy_len; j++) {
                    if (out < dst_size) {
                        dst[out++] = src[i + j];
                    }
                }
                
                // 跳过这部分已经被作为数据提取的字节
                // 这样能完美避免二进制固件中碰巧包含 "+IPD," 造成的误判
                i += copy_len; 
                continue; 
            }
        } else {
            // 如果不是 +IPD, 就跳过（无视周围的 \r\n、CLOSED、WIFI DISCONNECT 等垃圾数据）
            i++; 
        }
    }
    return out;
}

/* ---------- HTTP 下载测试 ---------- */
static void test_http_download(const char *url) {
    esp8266_test_uart_puts("\r\n[HTTP] 进入 test_http_download\r\n");

    if (url == NULL) {
        printf("[SKIP] HTTP 下载（未提供 URL）\r\n");
        return;
    }
    printf("\r\n[ESP8266] HTTP 下载测试: %s\r\n", url);

    /* ---------- 1. 解析 URL ---------- */
    static char host[64];
    static char path[128];
    uint16_t port = 80;
    memset(host, 0, sizeof(host));
    memset(path, 0, sizeof(path));

    const char *start = url;
    if (strncmp(start, "http://", 7) == 0) start += 7;

    const char *slash = strchr(start, '/');
    const char *colon = strchr(start, ':');

    if (colon && (!slash || colon < slash)) {
        size_t host_len = colon - start;
        if (host_len >= sizeof(host)) host_len = sizeof(host) - 1;
        memcpy(host, start, host_len);
        host[host_len] = '\0';
        port = (uint16_t)atoi(colon + 1);
    } else if (slash) {
        size_t host_len = slash - start;
        if (host_len >= sizeof(host)) host_len = sizeof(host) - 1;
        memcpy(host, start, host_len);
        host[host_len] = '\0';
    } else {
        strncpy(host, start, sizeof(host) - 1);
        host[sizeof(host) - 1] = '\0';
    }
    if (slash) {
        strncpy(path, slash, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    } else {
        strcpy(path, "/");
    }

    printf("  主机: %s, 端口: %u, 路径: %s\r\n", host, port, path);

    /* ---------- 2. 清理模块状态 ---------- */
    printf("[DBG] 发送 +++ 退出透传...\r\n");
    esp8266_send_data((const uint8_t*)"+++", 3);
    esp8266_test_delay_ms(500);

    printf("[DBG] 发送 AT+CIPCLOSE 关闭残留连接...\r\n");
    esp8266_close_tcp();
    esp8266_test_delay_ms(300);

    printf("[DBG] 设置 AT+CIPMUX=0 单连接模式...\r\n");
    esp8266_send_data((const uint8_t*)"AT+CIPMUX=0\r\n", 13);
    esp8266_test_delay_ms(500);

    /* ---------- 3. 建立 TCP 连接 ---------- */
    printf("[DBG] 开始 TCP 连接 (esp8266_connect_tcp)...\r\n");
    esp8266_status_t ret = esp8266_connect_tcp(host, port);
    printf("[DBG] TCP 连接返回: %d\r\n", ret);
    if (ret != ESP8266_OK) {
        printf("[FAIL] TCP 连接失败，无法继续 HTTP 测试\r\n");
        return;
    }
    printf("[INFO] TCP 连接成功，准备发送 HTTP 请求...\r\n");

    /* ---------- 4. 构造 HTTP GET 请求 ---------- */
    static char request[256];
    int req_len = snprintf(request, sizeof(request),
                           "GET %s HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Connection: close\r\n"
                           "\r\n",
                           path, host);
    printf("  请求报文:\r\n%s\r\n", request);

    /* ---------- 5. 发送请求 ---------- */
    printf("[DBG] 发送 HTTP 请求...\r\n");
    ret = esp8266_send_data((const uint8_t*)request, req_len);
    if (ret != ESP8266_OK) {
        printf("[FAIL] HTTP 请求发送失败\r\n");
        esp8266_close_tcp();
        return;
    }
    printf("[INFO] HTTP 请求已发送，等待响应...\r\n");

    /* ---------- 6. 接收原始数据（含 +IPD） ---------- */
    #define RAW_BUFFER_SIZE (32 * 1024)
    static uint8_t raw_buffer[RAW_BUFFER_SIZE];
    uint32_t raw_total = 0;
    uint32_t start_tick = esp8266_port_get_tick();
    const uint32_t timeout = 30000;
    int empty_count = 0;

    while ((esp8266_port_get_tick() - start_tick) < timeout) {
        uint8_t temp[256];
        uint16_t n = esp8266_receive_data(temp, sizeof(temp), 200);
        if (n == 0) {
            empty_count++;
            if (empty_count > 10) {
                printf("[DBG] 连续无数据，假定传输完成\r\n");
                break;
            }
            continue;
        }
        empty_count = 0;
        if (raw_total + n > RAW_BUFFER_SIZE) {
            printf("[ERROR] 原始缓冲区不足！\r\n");
            break;
        }
        memcpy(raw_buffer + raw_total, temp, n);
        raw_total += n;
    }

    printf("[DBG] 原始数据总大小: %lu 字节\r\n", raw_total);

    /* ---------- 7. 提取纯净 TCP 载荷 ---------- */
    #define CLEAN_BUFFER_SIZE (32 * 1024)
    static uint8_t clean_buffer[CLEAN_BUFFER_SIZE];
    
    // 使用新的状态机函数
    uint32_t clean_len = extract_ipd_payload(raw_buffer, raw_total, clean_buffer, CLEAN_BUFFER_SIZE);
    printf("[DBG] 清理后纯净载荷大小: %lu 字节\r\n", clean_len);

    if (clean_len == 0) {
        printf("[ERROR] 提取后无数据\r\n");
        esp8266_close_tcp();
        return;
    }

    /* ---------- 8. 解析 HTTP 头部和正文 ---------- */
    char *body_start = strstr((char*)clean_buffer, "\r\n\r\n");
    uint32_t body_offset = 0;
    if (body_start) {
        body_start += 4;
        body_offset = body_start - (char*)clean_buffer;
    } else {
        printf("[WARN] 未找到 HTTP 头部分隔符，可能数据格式异常\r\n");
        body_offset = 0;
    }

    uint32_t body_len = (clean_len > body_offset) ? (clean_len - body_offset) : 0;

    // 打印头部信息
    char header_buf[512] = {0};
    if (body_offset > 0 && body_offset < sizeof(header_buf)) {
        memcpy(header_buf, clean_buffer, body_offset);
        header_buf[body_offset] = '\0';
        printf("[INFO] HTTP 状态: %s\r\n", is_http_ok(header_buf) ? "200 OK" : "非200");
        int cl = extract_content_length(header_buf);
        if (cl > 0) {
            printf("[INFO] Content-Length: %d 字节\r\n", cl);
        }
    }

    printf("\r\n========== 接收统计 ==========\r\n");
    printf("原始总字节数: %lu\r\n", raw_total);
    printf("纯净TCP载荷大小: %lu\r\n", clean_len);
    printf("HTTP 头部长度: %lu\r\n", body_offset);
    printf("文件正文长度: %lu\r\n", body_len);

    if (body_len > 0) {
        print_hex_preview(clean_buffer + body_offset, body_len);
        if (body_len >= 8) {
            uint32_t msp = *(uint32_t*)(clean_buffer + body_offset);
            uint32_t pc = *(uint32_t*)(clean_buffer + body_offset + 4);
            if ((msp & 0xFF000000) == 0x20000000 && (pc & 0xFF000000) == 0x08000000) {
                printf("[INFO] 符合 STM32 固件特征 (MSP=0x%08X, PC=0x%08X)\r\n", msp, pc);
            } else {
                printf("[WARN] 可能不是 STM32 固件 (MSP=0x%08X, PC=0x%08X)\r\n", msp, pc);
            }
        }
    } else {
        printf("[WARN] 未收到任何正文数据\r\n");
    }

    esp8266_close_tcp();
    TEST_ASSERT(body_len > 0, "HTTP 下载测试（收到数据）");
}

/* ---------- 辅助测试函数 ---------- */
static void test_at_command(hal_uart_dev_t *dev) {
    (void)dev;
    printf("\r\n[ESP8266] AT 指令测试...\r\n");
    esp8266_status_t ret = esp8266_at_test();
    TEST_ASSERT(ret == ESP8266_OK, "AT 响应 OK");
}

static void test_wifi_connect(const char *ssid, const char *pwd) {
    if (ssid == NULL) {
        printf("[SKIP] WiFi 连接（未提供 SSID）\r\n");
        return;
    }
    printf("\r\n[ESP8266] 连接 WiFi: %s ...\r\n", ssid);
    esp8266_status_t ret = esp8266_connect_ap(ssid, pwd);
    TEST_ASSERT(ret == ESP8266_OK, "连接 AP 成功 (WIFI GOT IP)");
}

/* ---------- 主测试入口 ---------- */
void test_esp8266_full(const esp8266_test_config_t *config) {
    if (!config || !config->dev) {
        printf("[ERROR] ESP8266 测试配置无效\r\n");
        return;
    }

    esp8266_port_init_tick();

    printf("\r\n========== ESP8266 硬件自检开始 ==========\r\n");
    printf("[INFO] 初始化 ESP8266 UART...\r\n");
    esp8266_port_uart_init(config->dev);
    esp8266_test_delay_ms(500);
    esp8266_init(config->dev, NULL);

    test_at_command(config->dev);
    test_wifi_connect(config->ssid, config->password);

    printf("[DBG] WiFi 连接完成，即将调用 HTTP 下载测试...\r\n");
    fflush(stdout);

    test_http_download(config->http_url);

    printf("========== ESP8266 自检结束 ==========\r\n\r\n");
    while (1);
}
