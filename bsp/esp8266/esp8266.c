/**
 * @file    esp8266.c
 * @brief   ESP8266 驱动实现（AT 指令状态机）
 *
 * 核心思想：发送 AT 指令并等待期望的响应字符串。
 * 所有底层 I/O 均通过 esp8266_port.h 提供的抽象函数完成。
 * 本文件不直接访问任何硬件寄存器，实现了与 MCU 平台的完全解耦。
 */

#include "esp8266.h"        /* 包含自定义的 ESP8266 驱动接口头文件 */
#include <stdio.h>          /* 标准 I/O 函数，用于 snprintf 格式化字符串 */
#include <string.h>         /* 字符串处理函数，如 strlen, strstr, memcpy 等 */

/* ---- 模块内部静态变量 ---- */

/**
 * @brief 当前使用的 UART 设备指针。
 *        由 esp8266_init() 注入，后续所有操作都通过此指针进行。
 *        使用 static 限制作用域，外部不可见。
 */
static hal_uart_dev_t *esp_uart = NULL; /* 初始化静态指针为 NULL，表示未绑定设备 */

/**
 * @brief 外部注册的接收回调函数（当前版本暂未使用）。
 *        保留此注释，未来实现异步通知时启用。
 */
//static esp8266_recv_callback_t user_recv_cb = NULL; /* 已注释，暂不使用 */

/* ---- 内部辅助函数 ---- */

/**
 * @brief  发送一条 AT 指令，并阻塞等待期望的响应字符串。
 *
 * 本函数是 ESP8266 驱动最核心的功能，所有 AT 交互均依赖它。
 * 它会自动在指令末尾追加 "\r\n"，然后不断从 UART 读取响应数据，
 * 直到：
 *   1) 收到期望的字符串 → 返回 ESP8266_OK
 *   2) 检测到 "ERROR" 或 "FAIL" → 返回 ESP8266_ERROR
 *   3) 超时 → 返回 ESP8266_TIMEOUT
 *
 * @param cmd         AT 指令内容（不含 \r\n）
 * @param expect      期望在响应中出现的字符串（如 "OK", "CONNECT"）
 * @param timeout_ms  整体超时时间（毫秒）
 * @return            esp8266_status_t 状态码
 */
static esp8266_status_t esp8266_send_cmd(const char *cmd, const char *expect, uint32_t timeout_ms) {
    char cmd_buf[128];                     /* 命令缓冲区，用于存放带 \r\n 的完整指令 */
    uint8_t recv_buf[256] = {0};          /* 响应累积缓冲区，初始全0，确保字符串正确终止 */
    uint16_t recv_len = 0;                /* 当前已接收到的字节数 */

    if (esp_uart == NULL) return ESP8266_ERROR;  /* 设备未初始化，立即返回错误 */

    /* 1. 构造指令字符串：原指令 + "\r\n" */
    snprintf(cmd_buf, sizeof(cmd_buf), "%s\r\n", cmd);  /* 格式化命令，追加回车换行 */

    /* 2. 通过 UART 发送指令 */
    esp8266_port_uart_send(esp_uart, (const uint8_t *)cmd_buf, strlen(cmd_buf)); /* 发送命令字符串 */

    uint32_t start_time = esp8266_port_get_tick();  /* 记录发送开始时刻，用于超时判断 */

    /* 3. 循环接收响应，直到匹配期望、出错或超时 */
    while (1) {                             /* 无限循环，通过内部 return 退出 */
        uint8_t temp[32];                   /* 临时接收缓冲区，每次存放小块数据 */
        uint16_t n = esp8266_port_uart_recv(esp_uart, temp, sizeof(temp), 10); /* 等待10ms读取数据 */
        if (n > 0) {                        /* 如果实际接收到了字节 */
            if (recv_len + n < sizeof(recv_buf)) {  /* 检查累积缓冲区是否还有空间 */
                memcpy(recv_buf + recv_len, temp, n); /* 将新数据追加到累积缓冲区尾部 */
                recv_len += n;              /* 更新已接收长度 */
                recv_buf[recv_len] = '\0';  /* 添加字符串结束符，便于 strstr 操作 */
            }
        }
		
        /* 检查是否收到了期望的字符串 */
        if (strstr((const char *)recv_buf, expect) != NULL) {
            return ESP8266_OK;              /* 找到期望，返回成功 */
        }

        /* 检查是否出现错误标志 */
        if (strstr((const char *)recv_buf, "ERROR") != NULL ||
            strstr((const char *)recv_buf, "FAIL") != NULL) {
            return ESP8266_ERROR;           /* 模块返回错误，立即返回错误状态 */
        }

        /* 超时判断 */
        if (timeout_ms > 0 && (esp8266_port_get_tick() - start_time) >= timeout_ms) {
            return ESP8266_TIMEOUT;         /* 已超过设定的超时时间，返回超时 */
        }
    }
}

/* ---- 对外 API 实现 ---- */

/**
 * @brief 初始化 ESP8266 模块。
 *
 * 完成 UART 硬件初始化，等待模块稳定，并发送 "AT" 测试指令确认模块正常。
 *
 * @param dev     指向已构造的 hal_uart_dev_t 指针（如 HW_WIFI_UART）
 * @param recv_cb 接收回调函数指针（当前版本暂未使用，传 NULL 即可）
 * @return        状态码
 */
esp8266_status_t esp8266_init(hal_uart_dev_t *dev, esp8266_recv_callback_t recv_cb) {
    if (!dev) return ESP8266_ERROR;         /* 传入的设备指针为空，返回错误 */

    (void)recv_cb;                          /* 显式忽略参数 recv_cb，避免编译器警告 */
    esp_uart = dev;                         /* 将设备指针保存到模块静态变量中，供后续使用 */
    //user_recv_cb = recv_cb;               /* 保存回调（暂未启用） */

    esp8266_port_uart_init(esp_uart);       /* 初始化 UART 硬件（时钟、GPIO、波特率等） */
    esp8266_port_delay_ms(500);             /* 延时 500ms，等待 ESP8266 模块上电稳定 */
    return esp8266_send_cmd("AT", "OK", 2000); /* 发送 AT 测试指令，检查模块是否应答 OK */
}

/**
 * @brief 执行 AT 测试指令，检查模块是否正常。
 * @return 状态码
 */
esp8266_status_t esp8266_at_test(void) {
    return esp8266_send_cmd("AT", "OK", 2000); /* 直接发送 "AT"，期望响应 "OK" */
}

/**
 * @brief 连接 WiFi 热点（AP）。
 * @param ssid 热点名称
 * @param pwd  热点密码
 * @return     状态码，成功时返回 ESP8266_OK（已获取 IP 地址）
 */
esp8266_status_t esp8266_connect_ap(const char *ssid, const char *pwd) {
    char cmd[128];                                          /* 临时缓冲区存放 AT 命令 */
    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", ssid, pwd); /* 构造连接 AP 命令 */
    /* 连接热点可能耗时较长，设置 15 秒超时，期望看到 "WIFI GOT IP" 表示成功 */
    return esp8266_send_cmd(cmd, "WIFI GOT IP", 15000);
}

/**
 * @brief 建立 TCP 连接到指定的服务器。
 * @param ip   服务器 IP 地址（或域名，需模块支持 DNS）
 * @param port 服务器端口号
 * @return     状态码
 */
esp8266_status_t esp8266_connect_tcp(const char *ip, uint16_t port) {
    char cmd[128];                                          /* 临时缓冲区 */
    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u", ip, port); /* 构造 TCP 连接命令 */
    return esp8266_send_cmd(cmd, "CONNECT", 10000);         /* 发送命令，期望收到 "CONNECT" */
}

/**
 * @brief 通过 TCP 连接发送数据（命令模式）。
 *
 * 流程：发送 AT+CIPSEND=<len> → 等待 ">" 提示 → 发送原始数据 → 等待 "SEND OK"。
 *
 * @param data  数据缓冲区
 * @param len   数据长度
 * @return      状态码
 */
esp8266_status_t esp8266_send_data(const uint8_t *data, uint16_t len) {
    if (!esp_uart || !data || len == 0) return ESP8266_ERROR; /* 参数有效性检查 */

    /* 1. 通知模块即将发送的数据长度，并等待 ">" 提示符 */
    char at_cip_send[32];                                   /* 存放 AT+CIPSEND 命令 */
    snprintf(at_cip_send, sizeof(at_cip_send), "AT+CIPSEND=%u", len); /* 构造发送长度命令 */
    if (esp8266_send_cmd(at_cip_send, ">", 5000) != ESP8266_OK) {
        return ESP8266_ERROR;                               /* 未能进入数据发送就绪状态 */
    }

    /* 2. 发送实际数据 */
    esp8266_port_uart_send(esp_uart, data, len);            /* 将用户数据直接通过 UART 发出 */

    /* 3. 等待模块返回 "SEND OK" 表示发送成功 */
    return esp8266_send_cmd("", "SEND OK", 5000);           /* 参数 cmd 为空，因为数据已发完 */
}

/**
 * @brief 接收网络数据（原始接收，不做协议解析）。
 *
 * @param buffer     接收缓冲区
 * @param max_len    最大接收长度
 * @param timeout_ms 超时时间（毫秒）
 * @return           实际接收到的字节数
 */
uint16_t esp8266_receive_data(uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms) {
    return esp8266_port_uart_recv(esp_uart, buffer, max_len, timeout_ms); /* 直接透传底层接收 */
}

/**
 * @brief 关闭当前的 TCP 连接。
 * @return 状态码
 */
esp8266_status_t esp8266_close_tcp(void) {
    return esp8266_send_cmd("AT+CIPCLOSE", "CLOSED", 5000); /* 发送关闭连接命令，期望 "CLOSED" */
}

/**
 * @brief 手动建立 TCP 连接并发送 HTTP GET 请求，下载固件数据。
 *
 * 本函数适用于所有 AT 固件（不依赖 HTTP 专用指令），
 * 通过原始 TCP 连接发送 HTTP 请求，并提取响应体（自动跳过 HTTP 头）。
 *
 * @param host     服务器主机名（或 IP）
 * @param port     端口号（通常为 80）
 * @param path     资源路径（如 "/firmware.bin"）
 * @param buffer   存放响应体数据的缓冲区
 * @param max_len  缓冲区最大长度
 * @param out_len  输出参数，实际接收到的数据长度
 * @return         状态码
 */
esp8266_status_t esp8266_http_download_manual(const char *host,
                                              uint16_t port,
                                              const char *path,
                                              uint8_t *buffer,
                                              uint16_t max_len,
                                              uint16_t *out_len) {
    /* 1. 建立 TCP 连接 */
    if (esp8266_connect_tcp(host, port) != ESP8266_OK) {
        return ESP8266_ERROR;                               /* 连接失败则直接返回错误 */
    }

    /* 2. 构造 HTTP GET 请求报文 */
    char request[256];                                      /* HTTP 请求缓冲区 */
    int req_len = snprintf(request, sizeof(request),
                           "GET %s HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Connection: close\r\n"
                           "\r\n",
                           path, host);                     /* 格式化 HTTP 请求 */
    /* 3. 发送 HTTP 请求 */
    if (esp8266_send_data((const uint8_t *)request, req_len) != ESP8266_OK) {
        esp8266_close_tcp();                                /* 发送失败，关闭连接 */
        return ESP8266_ERROR;
    }

    /* 4. 循环接收响应，解析 HTTP 头并提取响应体 */
    uint16_t total = 0;                                     /* 已保存的响应体字节数 */
    uint8_t header_found = 0;                               /* 标志：是否已找到 HTTP 头结束标志 */
    uint32_t start_tick = esp8266_port_get_tick();          /* 记录开始接收时间 */

    while (total < max_len && (esp8266_port_get_tick() - start_tick) < 30000) {
        uint8_t temp[64];                                   /* 临时接收块 */
        uint16_t n = esp8266_receive_data(temp, sizeof(temp), 200); /* 每次等待200ms */
        if (n == 0) break;                                  /* 无数据，退出循环 */

        if (!header_found) {
            /* 在接收的数据中查找 "\r\n\r\n"（HTTP 头结束标志） */
            char *body = strstr((const char *)temp, "\r\n\r\n");
            if (body != NULL) {
                body += 4;                                  /* 跳过 "\r\n\r\n" */
                uint16_t header_bytes = body - (const char *)temp; /* 头部占用的字节数 */
                uint16_t body_bytes = n - header_bytes;     /* 当前帧中属于响应体的字节数 */
                if (total + body_bytes <= max_len) {
                    memcpy(buffer + total, body, body_bytes); /* 复制响应体到用户缓冲区 */
                    total += body_bytes;                    /* 更新已接收总数 */
                }
                header_found = 1;                           /* 头部处理完毕，后续直接接收数据 */
            }
        } else {
            /* 头部已过，剩余数据直接存入输出缓冲区 */
            if (total + n <= max_len) {
                memcpy(buffer + total, temp, n);            /* 复制数据 */
                total += n;                                 /* 累加接收长度 */
            }
        }
    }

    /* 5. 关闭 TCP 连接 */
    esp8266_close_tcp();                                    /* 断开连接 */

    if (out_len) *out_len = total;                          /* 将实际接收长度传出 */
    return (total > 0) ? ESP8266_OK : ESP8266_ERROR;        /* 有数据则成功，否则失败 */
}

/**
 * @brief 接收并解析命令模式下的 "+IPD,<len>:<data>" 格式数据，返回纯数据。
 *
 * ESP8266 在命令模式下收到 TCP 数据时，会通过 UART 输出 "+IPD,<数据长度>:<数据内容>"。
 * 本函数自动完成：
 *   1. 等待 UART 上出现数据（超时则返回 0）
 *   2. 查找 "+IPD," 字符串
 *   3. 解析长度字段
 *   4. 跳过 ':' 并提取后续纯数据
 *
 * @param buffer     存放纯数据的缓冲区
 * @param max_len    缓冲区最大长度
 * @param timeout_ms 超时时间（毫秒）
 * @return           实际提取的纯数据字节数
 */
uint16_t esp8266_parse_ipd_data(uint8_t *buffer, uint16_t max_len, uint32_t timeout_ms) {
    uint8_t raw[512];                                       /* 原始接收缓冲区 */
    uint16_t raw_len = esp8266_receive_data(raw, sizeof(raw), timeout_ms); /* 接收数据 */
    if (raw_len < 4) return 0;                              /* 至少需要 "+IPD" 三个字符，长度不足则返回0 */

    /* 查找 "+IPD," */
    char *ipd_ptr = strstr((const char *)raw, "+IPD,");     /* 在接收数据中寻找 "+IPD," */
    if (!ipd_ptr) return 0;                                 /* 未找到，返回0 */

    /* 跳过 "+IPD," 五个字符，开始解析长度 */
    char *len_str = ipd_ptr + 5;                            /* len_str 指向长度数字的起始位置 */
    uint16_t data_len = 0;                                  /* 解析出的数据长度 */
    while (*len_str >= '0' && *len_str <= '9') {            /* 逐字符解析数字 */
        data_len = data_len * 10 + (*len_str - '0');        /* 将字符数字转换为整数并累加 */
        len_str++;                                          /* 指针后移 */
    }
    if (*len_str != ':') return 0;                          /* 格式错误，应紧跟 ':' */

    len_str++;                                              /* 跳过 ':'，指向实际数据起始 */
    uint16_t remaining = raw_len - (len_str - (char *)raw); /* 计算缓冲区剩余字节数 */
    uint16_t copy_len = (data_len < remaining) ? data_len : remaining; /* 取较小值避免越界 */
    if (copy_len > max_len) copy_len = max_len;             /* 限制最大复制长度 */

    memcpy(buffer, len_str, copy_len);                      /* 拷贝纯数据到用户缓冲区 */
    return copy_len;                                        /* 返回实际复制的字节数 */
}



// ========== Bsp/esp8266.c (追加到文件末尾) ==========

#include <stdlib.h> // 需要用到 atoi

/* 内部辅助：精准提取 IPD 载荷 (状态机模式) */
static uint32_t extract_ipd_payload(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_size) {
    uint32_t out = 0;
    uint32_t i = 0;
    while (i < src_len) {
        if (i + 5 <= src_len && src[i] == '+' && src[i+1] == 'I' && src[i+2] == 'P' && src[i+3] == 'D' && src[i+4] == ',') {
            i += 5;
            uint32_t data_len = 0;
            while (i < src_len && src[i] >= '0' && src[i] <= '9') {
                data_len = data_len * 10 + (src[i] - '0');
                i++;
            }
            if (i < src_len && src[i] == ':') {
                i++; // 跳过 ':'
                uint32_t copy_len = data_len;
                if (i + copy_len > src_len) copy_len = src_len - i; 

                for (uint32_t j = 0; j < copy_len; j++) {
                    if (out < dst_size) dst[out++] = src[i + j];
                }
                i += copy_len; 
                continue; 
            }
        } else {
            i++; 
        }
    }
    return out;
}

/* 核心下载接口：供 App 层调用 */
esp8266_status_t esp8266_http_download_firmware(const char *url, uint8_t *out_buffer, uint32_t max_len, uint32_t *out_bin_len) {
    if (!url || !out_buffer || !out_bin_len) return ESP8266_ERROR;

    /* 1. 解析 URL (简化版) */
    char host[64] = {0};
    char path[128] = {0};
    uint16_t port = 80;

    const char *start = url;
    if (strncmp(start, "http://", 7) == 0) start += 7;
    const char *slash = strchr(start, '/');
    const char *colon = strchr(start, ':');

    if (colon && (!slash || colon < slash)) {
        strncpy(host, start, colon - start);
        port = (uint16_t)atoi(colon + 1);
    } else if (slash) {
        strncpy(host, start, slash - start);
    } else {
        strcpy(host, start);
    }
    if (slash) strcpy(path, slash);
    else strcpy(path, "/");

    /* 2. 建立连接并发送 GET 请求 */
    esp8266_send_data((const uint8_t*)"+++", 3);
    esp8266_port_delay_ms(500);
    esp8266_close_tcp();
    esp8266_send_data((const uint8_t*)"AT+CIPMUX=0\r\n", 13);
    
    if (esp8266_connect_tcp(host, port) != ESP8266_OK) return ESP8266_ERROR;

    char request[256];
    int req_len = snprintf(request, sizeof(request),
                           "GET %s HTTP/1.1\r\n"
                           "Host: %s\r\n"
                           "Connection: close\r\n\r\n", path, host);
                           
    if (esp8266_send_data((const uint8_t*)request, req_len) != ESP8266_OK) {
        esp8266_close_tcp();
        return ESP8266_ERROR;
    }

    /* 3. 接收原始数据 (这里为了方便移植，暂时使用动态内存或静态大数组) */
    // 注意：企业级做法通常是流式接收，这里为了兼容你的测试逻辑先保留全量缓存
    #define RAW_BUF_SIZE (32 * 1024)
    uint8_t *raw_buf = (uint8_t *)malloc(RAW_BUF_SIZE);
    if (!raw_buf) {
        esp8266_close_tcp();
        return ESP8266_ERROR;
    }

    uint32_t raw_total = 0;
    uint32_t start_tick = esp8266_port_get_tick();
    int empty_count = 0;

    while ((esp8266_port_get_tick() - start_tick) < 30000) {
        uint8_t temp[256];
        uint16_t n = esp8266_receive_data(temp, sizeof(temp), 200);
        if (n == 0) {
            if (++empty_count > 10) break; // 连续无数据，视为传输完毕
            continue;
        }
        empty_count = 0;
        if (raw_total + n <= RAW_BUF_SIZE) {
            memcpy(raw_buf + raw_total, temp, n);
            raw_total += n;
        } else {
            break; // 缓冲溢出
        }
    }
    esp8266_close_tcp();

    /* 4. 提取纯净载荷 & 剔除 HTTP 头 */
    uint32_t clean_len = extract_ipd_payload(raw_buf, raw_total, out_buffer, max_len);
    free(raw_buf); // 释放内存

    if (clean_len == 0) return ESP8266_ERROR;

    char *body_start = strstr((char*)out_buffer, "\r\n\r\n");
    if (body_start) {
        body_start += 4;
        uint32_t header_len = body_start - (char*)out_buffer;
        *out_bin_len = clean_len - header_len;
        
        // 将真正的二进制固件向前移动，覆盖掉 HTTP 头部
        memmove(out_buffer, body_start, *out_bin_len);
        return ESP8266_OK;
    }

    return ESP8266_ERROR; // 没找到 HTTP 头，数据不合法
}
