#include <8052.h>
#include "time0.h"
/**
 * @brief 定时器0初始化
 * @param none
 * @retval none
 */
void timer0Init(void) {
    TMOD = (TMOD & 0xF0) | 0x01;   /* 定时器0 方式1(16位); 高4位保留, 不动定时器1 */
    /**11.0592Mhz / 12 = 921600次/秒, 1ms需要921600 * 0.001 = 921.6 = 922次 65536-922 = 64614 */
    /** 1ms需要设置的值 */
    TH0 = 64614 / 256;
    TL0 = 64614 % 256;
    TF0 = 0; //清除TF0标志
    ET0 = 1; //开启定时器中断
    EA = 1; // 开启总中断
    PT0 = 0; // 中断优先级设置0:低优先级
    TR0 = 1; // 允许定时器0计数
}

/**
 * 定时器中断模版,使用时复制就行
 *
void Timer0_Routine(void) __interrupt (1) {
    static unsigned int T0Counter;
    TH0 = 64614 / 256;
    TL0 = 64614 % 256;
    T0Counter++;
    if (T0Counter > 1000)
    {
        T0Counter = 0;
        P2_0 = P2_0 ^ 0x01;
    }
}
*/
