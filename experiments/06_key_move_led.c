/**************************************************************
 * 实验 06: 两个按键控制"亮点"左右移动
 * ------------------------------------------------------------
 * 引脚: K1 = P3.1 (往左走), K2 = P3.0 (往右走)
 *       P2 = 8 个 LED, 低电平点亮
 *
 * 思路: 用一个 0~7 的下标 counter 记"现在亮第几颗",
 *       P2 = ~(1 << counter) 就能只点亮第 counter 颗.
 *
 * 关键: counter 是 unsigned char, 减到 0 再减会变成 255,
 *       所以必须先判断边界, 不能写 if (counter < 0) ——
 *       无符号数永远不小于 0, 那个判断永远不成立.
 *
 * 提示: P3.0/P3.1 是串口脚, 测串口时别按 K1/K2.
 **************************************************************/

#include <8052.h>
#include "delay.h"

void main(void)
{
    unsigned char counter = 0;          /* 0~7: 当前亮第几颗 */

    P2 = (unsigned char)(~(0x01 << counter));   /* 先点亮 D1 */

    while (1) {
        if (P3_1 == 0) {                /* K1: 往左 */
            Delay1ms(20);
            while (P3_1 == 0) {
                ;
            }
            Delay1ms(20);

            counter++;
            if (counter >= 8) {
                counter = 0;            /* 走到 D8 再回到 D1 */
            }
            P2 = (unsigned char)(~(0x01 << counter));
        }

        if (P3_0 == 0) {                /* K2: 往右 */
            Delay1ms(20);
            while (P3_0 == 0) {
                ;
            }
            Delay1ms(20);

            if (counter == 0) {         /* 先判断, 不要让它减成 255 */
                counter = 7;
            } else {
                counter--;
            }
            P2 = (unsigned char)(~(0x01 << counter));
        }
    }
}
