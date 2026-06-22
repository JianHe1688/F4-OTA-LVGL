/**
 * @file    esp8266.h
 * @brief   ESP8266 WiFi 模块驱动（AT 指令模式）
 *
 * 本模块提供以下功能：
 *   - 初始化模块并测试 AT 指令
 *   - 连接 WiFi 热点
 *   - 建立/关闭 TCP 连接
 *   - 发送/接收网络数据
 *
 * 所有操作均通过 esp8266_port.h 中的硬件抽象接口实现，
 * 因此本模块不包含任何与硬件直接相关的代码，可复用性极强。
 */
#ifndef __ESP8266_H
#define __ESP8266_H

#include "esp8266_port.h"
#include <stdint.h>

/* 操作返回状态 */
typedef enum {
    ESP8266_OK = 0,
    ESP8266_ERROR,
    ESP8266_TIMEOUT,
    ESP8266_BUSY
} esp8266_status_t;

/* 接收回调函数类型（当收到网络数据时自动调用，目前未实现自动回调，预留） */
typedef void (*esp8266_recv_callback_t)(const uint8_t *data, uint16_t len);

/* ---------- 基本控制 ---------- */
esp8266_status_t esp8266_init(hal_uart_dev_t *dev, esp8266_recv_callback_t recv_cb);
esp8266_status_t esp8266_at_test(void);

/* ---------- WiFi 连接 ---------- */
esp8266_status_t esp8266_connect_ap(const char *ssid, const char *pwd);

/* ---------- TCP 连接管理 ---------- */
esp8266_status_t esp8266_connect_tcp(const char *ip, uint16_t port);
esp8266_status_t esp8266_close_tcp(void);

/* ---------- 数据收发 ---------- */
esp8266_status_t esp8266_send_data(const uint8_t *data, uint16_t len);
uint16_t esp8266_receive_data(uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms);


// ========== OTA 固件下载（HTTP GET） ==========

/**
 * @brief 通过手动建立 TCP 连接，发送 HTTP GET 请求下载固件
 * @param host      服务器域名或 IP
 * @param port      端口（通常 80）
 * @param path      资源路径（如 "/firmware.bin"）
 * @param buffer    存放接收数据的缓冲区
 * @param max_len   缓冲区最大长度
 * @param out_len   实际接收的数据长度（输出参数）
 * @return ESP8266_OK 成功，其他为错误
 */
esp8266_status_t esp8266_http_download_manual(const char *host,
                                              uint16_t port,
                                              const char *path,
                                              uint8_t *buffer,
                                              uint16_t max_len,
                                              uint16_t *out_len);

// ========== IPD 数据解析辅助 ==========

/**
 * @brief 接收 TCP 数据，并自动解析 +IPD 格式，提取纯数据部分
 * @param buffer     存放纯数据的缓冲区
 * @param max_len    缓冲区最大长度
 * @param timeout_ms 超时时间（毫秒）
 * @return 实际提取的纯数据长度（0 表示未收到有效 IPD 数据）
 */
uint16_t esp8266_parse_ipd_data(uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms);
											  
/**
 * @brief 通过 HTTP GET 下载纯净的固件二进制流 (已自动过滤 +IPD 和 HTTP 头)
 * @param url         完整的下载链接，例如 "http://10.217.85.23:8080/Project.bin"
 * @param out_buffer  用于存放最终纯净二进制固件的缓冲区
 * @param max_len     缓冲区最大容量
 * @param out_bin_len 实际成功下载的纯净固件字节数（输出参数）
 * @return 状态码 (ESP8266_OK 表示成功)
 */
esp8266_status_t esp8266_http_download_firmware(const char *url, 
                                                uint8_t *out_buffer, 
                                                uint32_t max_len, 
                                                uint32_t *out_bin_len);

#endif
