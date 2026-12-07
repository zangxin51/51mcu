/**************************************************************
 * 实验 17: 定时器 + LCD1602 数字时钟
 * ------------------------------------------------------------
 * 思路: 定时器 1ms 中断里做"秒"的累加, 主循环只负责刷屏.
 *       这就是"中断做计数, 主循环做显示"的经典分工.
 *
 * 关键: hour/min/sec 在中断里改、主循环里读, 必须加 volatile.
 *
 * 硬件: 数据线 P0, RS=P2.6, RW=P2.5, EN=P2.7
 *       注意 LCD 和数码管位选(P2.2~P2.4)不冲突, 但和
 *       main.c 里的 LED 计数(整口写 P2)会打架.
 **************************************************************/

#include <8052.h>
#include "LCD1602.h"
#include "time0.h"

volatile unsigned char hour = 23;
volatile unsigned char min = 59;
volatile unsigned char sec = 40;

void main(void)
{
    timer0Init();
    LCD_Init();
    LCD_ShowString(1, 1, "Clock: ");
    LCD_ShowString(2, 1, "  :  :");

    while (1) {
        /* 一直刷, 数字变了立刻就能看到 */
        LCD_ShowNum(2, 1, hour, 2);
        LCD_ShowNum(2, 4, min, 2);
        LCD_ShowNum(2, 7, sec, 2);
    }
}

void Timer0_Routine(void) __interrupt (1)
{
    static unsigned int t0Count = 0;

    TH0 = 64614 / 256;
    TL0 = 64614 % 256;
    t0Count++;

    if (t0Count >= 1000) {          /* 1 秒 */
        t0Count = 0;

        sec++;
        if (sec == 60) {
            sec = 0;
            min++;
        }
        if (min == 60) {
            min = 0;
            hour++;
        }
        if (hour == 24) {
            hour = 0;
        }
    }
}
