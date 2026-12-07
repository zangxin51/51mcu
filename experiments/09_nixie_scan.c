/**************************************************************
 * 实验 09: 动态数码管 —— 同时显示 1~8
 * ------------------------------------------------------------
 * 原理: 8 位数码管共用同一组段选线(P0), 同一时刻只能亮一位.
 *       让每一位亮 2ms, 8 位轮流一遍只要 16ms(62.5Hz),
 *       高于人眼闪烁频率, 看起来就是 8 位同时亮.
 *       这就是"动态扫描".
 *
 * 关键: 换下一位之前先把 P0 清 0(消影), 否则上一位的笔画
 *       会短暂"拖"到下一位上, 看起来像残影.
 *
 * 说明: 实验 10 会把这段代码抽成 src/nixie.c 里的驱动.
 **************************************************************/

#include <8052.h>
#include "delay.h"

static unsigned char __code SEG_CODE[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66,
    0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

static void Nixie(unsigned char location, unsigned char number)
{
    switch (location) {
        case 1: P2_4 = 1; P2_3 = 1; P2_2 = 1; break;
        case 2: P2_4 = 1; P2_3 = 1; P2_2 = 0; break;
        case 3: P2_4 = 1; P2_3 = 0; P2_2 = 1; break;
        case 4: P2_4 = 1; P2_3 = 0; P2_2 = 0; break;
        case 5: P2_4 = 0; P2_3 = 1; P2_2 = 1; break;
        case 6: P2_4 = 0; P2_3 = 1; P2_2 = 0; break;
        case 7: P2_4 = 0; P2_3 = 0; P2_2 = 1; break;
        case 8: P2_4 = 0; P2_3 = 0; P2_2 = 0; break;
        default: break;
    }

    if (number <= 9) {
        P0 = SEG_CODE[number];
    }

    Delay1ms(2);        /* 这一位保持 2ms */
    P0 = 0x00;          /* 消影: 关掉所有段, 再换下一位 */
}

void main(void)
{
    while (1) {
        Nixie(1, 1);
        Nixie(2, 2);
        Nixie(3, 3);
        Nixie(4, 4);
        Nixie(5, 5);
        Nixie(6, 6);
        Nixie(7, 7);
        Nixie(8, 8);
    }
}
