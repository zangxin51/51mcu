/**************************************************************
 * 实验 18: 串口通信 —— 回显 + LCD 显示收到的字节数
 *
 *  程序做四件事:
 *    1. 上电发一句问候
 *    2. 你发什么, 它就原样发回来(回显)
 *    3. LCD1602 显示"已收到的字节数"
 *    4. P2.0~P2.4 的 LED 也用二进制显示这个数
 *
 *  和上一版的区别: 收发改成"中断 + 环形缓冲"(见 UART.c), 所以
 *  主循环刷 10ms 的 LCD 时, 串口照样能把数据收进缓冲区, 不会丢字节.
 *
 *  主循环就两件事:
 *    1. 缓冲区里有数据 -> 取出来, 回显, 计数
 *    2. 缓冲区空了, 且刚收到过行尾 -> 刷一次 LCD
 *
 *  接线:
 *    - USB 线接板子, P5 的 1-2、3-4 用跳线帽短接(CH340 <-> P3.0/P3.1)
 *    - LCD1602: 数据 P0, RS=P2.6, RW=P2.5, EN=P2.7
 *      (所以 LED 只剩 P2.0~P2.4 能用, P2.5~P2.7 归 LCD)
 **************************************************************/

#include "8052.h"
#include "../src/UART.h"
#include "../src/LCD1602.h"

void main(void)
{
    unsigned char c;
    unsigned int count = 0;          /* 已收到的字节数 */
    unsigned char refresh = 0;       /* 1 = LCD 该刷新了 */

    UART_Init();
    P2 = 0xFF;                       /* LED 全灭(低电平才亮) */

    UART_SendString("\r\nHello 51!\r\n");
    UART_SendString("Type something, it will echo back.\r\n");

    LCD_Init();
    LCD_ShowNum(1, 1, count, 4);

    while (1) {
        /* ---------- 1. 把缓冲区里已有的数据全部取出来处理 ----------
         * 这些字节是串口中断收到的, 主循环只是"取货".
         * 发送也交给中断排队, 所以这里不会像查询方式那样被 1ms/字节拖住.
         */
        while (UART_ReadChar(&c)) {
            UART_SendByte(c);        /* 原样发回去: 回显 */

            count++;

            /* 只改 P2.0~P2.4 这 5 颗灯:
             * P2.5/P2.6/P2.7 是 LCD 的 RW/RS/EN, 整口写会把 LCD 命令线搞乱 */
            P2 = (unsigned char)((P2 & 0xE0) | ((unsigned char)(~count) & 0x1F));

            if (c == '\r' || c == '\n') {
                refresh = 1;         /* 一次发送结束 */
            }
        }

        /* ---------- 2. 缓冲区空了, 才去刷 LCD ----------
         * LCD 刷一次(定位 + 4 位数字)要 10ms 左右, 这期间串口的字节
         * 会被中断收进缓冲区(32 字节, 够兜 33ms), 等刷完再继续处理.
         */
        if (refresh) {
            refresh = 0;
            LCD_ShowNum(1, 1, count, 4);
        }
    }
}
