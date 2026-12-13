/**************************************************************
 * UART.c —— 串口驱动(中断方式)
 *
 * 和上一版(查询方式)的区别:
 *
 *   查询方式: 主循环必须一直 if (RI == 0) continue;  盯着标志位。
 *             主循环里只要有一个耗时操作(LCD 刷新要 10ms), 这 10ms
 *             内到达的字节就会丢(8051 的接收缓冲只有 1 个字节)。
 *
 *   中断方式: 硬件每收完一个字节就自动跳到 UART_ISR, 在中断里把它
 *             存进"接收缓冲区"; 主循环想什么时候取就什么时候取。
 *             就算主循环正在刷 10ms 的 LCD, 数据也照样被存下来。
 *
 * 两个坑(很重要):
 *   1. 开了 ES 以后, RI(收到) 和 TI(发完) 都会进**同一个**中断(4号),
 *      所以里面两个标志都要处理。
 *   2. 如果只处理 RI、不管 TI, TI 会一直保持 1 —— 退出中断马上又进去,
 *      单片机看起来像死机。江协的例子是在中断里回显, 发送完顺手把 TI
 *      清了, 正好避开; 但只要主循环里也要发数据(比如开机横幅), 就必须
 *      像本文件这样, 把发送也交给中断来做。
 **************************************************************/

#include "8052.h"

/* ==================== 配置 ==================== */
#define FOSC            11059200UL  /* 晶振频率 */
#define BAUD            9600        /* 波特率, 要和串口助手一致 */

/* baud = (Fosc / 12) / (32 * (256 - TH1))  ==>  TH1 = 256 - Fosc/(384*BAUD) */
#define TH1_VAL         ((unsigned char)(256UL - FOSC / (384UL * BAUD)))

/* 缓冲区大小, 必须是 2 的幂(用 & 代替 % 取模更快)。
 * 32 字节: 9600bps 下能兜住约 33ms 的连续数据, 比 LCD 刷新的 10ms 富余。
 * 放在 __xdata(片内扩展 RAM)里: STC89C52RC 的 512B RAM = 256B 内部 RAM
 * + 256B 扩展 RAM, 内部 RAM 要留给栈和变量, 缓冲放扩展 RAM 不挤占栈。 */
#define RX_SIZE         32u
#define TX_SIZE         32u

/* ==================== 接收缓冲(中断写, 主循环读) ==================== */
static volatile __xdata unsigned char rx_buf[RX_SIZE];
static volatile unsigned char rx_head = 0;   /* 中断往里放 */
static volatile unsigned char rx_tail = 0;   /* 主循环往外取 */

/* ==================== 发送缓冲(主循环写, 中断读) ==================== */
static volatile __xdata unsigned char tx_buf[TX_SIZE];
static volatile unsigned char tx_head = 0;   /* 主循环往里放 */
static volatile unsigned char tx_tail = 0;   /* 中断往外发 */
static volatile unsigned char tx_busy = 0;   /* 1: 正在发, 0: 发送器空闲 */

/* ==================== 初始化 ==================== */
void UART_Init(void)
{
    SCON = 0x50;                     /* 方式1: 8 位数据; REN=1 允许接收 */
    TMOD = (TMOD & 0x0F) | 0x20;     /* 定时器1 方式2: 8 位自动重装(产生波特率) */
    TH1 = TH1_VAL;                   /* 9600bps 时是 0xFD */
    TL1 = TH1_VAL;
    TR1 = 1;                         /* 启动定时器1 */

    TI = 0;
    RI = 0;
    ES = 1;                          /* 允许串口中断(收、发共用) */
    EA = 1;                          /* 开总中断 */
}

/* ==================== 串口中断(中断号 4) ====================
 * 进中断后必须自己清 TI/RI, 否则会一直重复进中断
 */
void UART_ISR(void) __interrupt(4)
{
    unsigned char c;
    unsigned char next;

    /* ---- 发送: 上一个字节发完了, 从发送缓冲里取下一个 ---- */
    if (TI) {
        TI = 0;
        if (tx_tail != tx_head) {
            SBUF = tx_buf[tx_tail];
            tx_tail = (unsigned char)((tx_tail + 1) & (TX_SIZE - 1));
        } else {
            tx_busy = 0;             /* 发完了, 下次可以直接写 SBUF */
        }
    }

    /* ---- 接收: 收到一个字节, 存进接收缓冲 ---- */
    if (RI) {
        c = SBUF;                    /* 读 SBUF 会硬件清 RI, 这里再手动清一次更保险 */
        RI = 0;

        next = (unsigned char)((rx_head + 1) & (RX_SIZE - 1));
        if (next != rx_tail) {       /* 缓冲没满才存, 满了就丢掉 */
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
}

/* ==================== 发送 ==================== */
void UART_SendByte(unsigned char c)
{
    unsigned char next;

    /* 缓冲满就等中断把数据发出去(9600bps 下一字节约 1ms) */
    do {
        next = (unsigned char)((tx_head + 1) & (TX_SIZE - 1));
    } while (next == tx_tail);

    EA = 0;                          /* 临界区: 别让中断插进来改 head/busy */
    if (tx_busy) {                   /* 正在发: 排队 */
        tx_buf[tx_head] = c;
        tx_head = next;
    } else {                         /* 空闲: 直接启动第一个字节 */
        tx_busy = 1;
        SBUF = c;
    }
    EA = 1;
}

void UART_SendString(const char *s)
{
    while (*s) {
        UART_SendByte((unsigned char)(*s));
        s++;
    }
}

/* ==================== 接收 ==================== */
/* 有数据返回 1 并填 *c; 没数据返回 0 */
unsigned char UART_ReadChar(unsigned char *c)
{
    if (rx_head == rx_tail) {
        return 0;
    }
    *c = rx_buf[rx_tail];
    rx_tail = (unsigned char)((rx_tail + 1) & (RX_SIZE - 1));
    return 1;
}
