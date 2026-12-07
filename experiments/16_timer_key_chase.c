/**************************************************************
 * 实验 16: 定时器 + 独立按键 —— 控制流水灯方向
 * ------------------------------------------------------------
 * 思路: 定时器每 1s 移一位(主循环不管灯),
 *       主循环只负责读按键, 按 K1 切换方向.
 *
 * 关键 1: 中断和主循环共享的变量要加 volatile
 *         否则编译器可能把它缓存进寄存器, 主循环读到旧值.
 *
 * 关键 2: crol/cror 是 utils.c 里的循环左移/右移,
 *         0xFE 循环左移: 1111 1110 -> 1111 1101 -> ... -> 0111 1111 -> 1111 1110
 *         那个 0 就在 LED 上"跑"起来了.
 *
 * 关键 3: key.c 里的 getKey() 是"按下并松手后返回值",
 *         而且 P3.0/P3.1 也是串口脚, 测串口时别按.
 **************************************************************/

#include <8052.h>
#include "utils.h"
#include "time0.h"
#include "key.h"

volatile unsigned char ledMode = 0;     /* 0: 左移  1: 右移 */

void main(void)
{
    unsigned char key;

    P2 = 0xFE;              /* 从 D1 亮开始 */
    timer0Init();

    while (1) {
        key = getKey();
        if (key == 1) {     /* K1 切换方向 */
            ledMode = (unsigned char)(1 - ledMode);
        }
    }
}

void Timer0_Routine(void) __interrupt (1)
{
    static unsigned int t0Count = 0;

    TH0 = 64614 / 256;
    TL0 = 64614 % 256;
    t0Count++;

    if (t0Count >= 1000) {          /* 每 1 秒移一位 */
        t0Count = 0;
        if (ledMode == 0) {
            P2 = crol(P2, 1);
        } else {
            P2 = cror(P2, 1);
        }
    }
}
