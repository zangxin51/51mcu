/**************************************************************
 * 实验 22: PWM —— 按键调速（Timer0 方式2，8 位自动重装）
 * ------------------------------------------------------------
 * 现象：与 22_pwm_02.c 一样，MOTOR（P1.0）输出 PWM，按 K1 循环切换
 *       1、2、3、0 四档（对应 compare=5、50、100、0，高电平分别
 *       约 5%、50%、100%、0%），第 1 位数码管显示档位。
 *
 * 和 02 的区别：定时器从方式1（16 位软件重装）改成方式2
 * （8 位自动重装）。方式2 在 TL0 溢出时由硬件自动把 TH0 装回 TL0，
 * 不用等进了中断再写，因此中断响应耗时不再算进 PWM 周期。
 *
 * 时间怎么算（11.0592MHz / 12 = 921600 次/秒）：
 *   256 - 92 = 164 = 0xA4
 *   TL0 装入 0xA4，数 92 个机器周期后溢出：
 *   92 / 921600 ≈ 99.83us（约 100us，中断约 10kHz）
 *   counter 0~99 走一圈：100 × 99.83us ≈ 9.98ms
 *   → PWM 约 100Hz。10kHz 是定时器节拍，不是 PWM 频率。
 *
 * 寄存器：
 *   TMOD 低 4 位 = 0010（M1M0=10，方式2）；高 4 位保留给定时器1。
 *   TH0 = TL0 = 0xA4：TH0 是重装值，TL0 也要给初值，第一圈从它开始数。
 *   中断里不能再写 TH0/TL0，否则会打乱硬件自动重装。
 *
 * 中断里只做三件事：counter++、到 100 回 0、按 compare 控制 MOTOR。
 * 不再用 counter %= 100：它会被 SDCC 编成 __modsint 库调用，导致中断
 * 超过 100us、PWM 掉到 60Hz（踩坑过程见 22_pwm_02.c）。
 *
 * 实测（compare=50）：周期 9.983375ms，频率 100.167Hz，占空比 49.98%
 *   图：experiments/experiments_photos/22_03_0.png
 * 引脚：MOTOR = P1.0；P1 口也接矩阵键盘，不能同时用矩阵键盘。
 **************************************************************/
#include <8052.h>
#include "key.h"
#include "nixie.h"

#define MOTOR P1_0

// counter 在中断里改、compare 在主循环里改：共享变量要加 volatile。
volatile unsigned char counter, compare;
// 按钮调速
unsigned char keyNum,speed;

void timer0InitFormotor(void) {
    // 方式2：8 位自动重装；低4位写 0010，高4位（定时器1）不动。
    TMOD = (TMOD & 0xF0) | 0x02;
    // 11.0592MHz / 12 = 921600 次/秒；256 - 92 = 164 = 0xA4。
    // TH0 是重装值，TL0 是初值；两者都给 0xA4，第一轮才是完整的 100us。
    TH0 = 0xa4;
    TL0 = 0xa4;
    TF0 = 0; //清除TF0标志
    ET0 = 1; //开启定时器中断
    EA = 1; // 开启总中断
    PT0 = 0; // 中断优先级设置0:低优先级
    TR0 = 1; // 允许定时器0计数
}
void main(void) {

    timer0InitFormotor();
    while (1) {
        keyNum = getKey();      // 按下并松手后返回 1~4
        if (keyNum) {           // 本实验只处理 K1
            if (keyNum == 1) {
                speed++;
                speed%=4;       // 0→1→2→3→0 循环
                if (speed == 0) compare = 0;   // 高电平 0%：停
                if (speed == 1) compare = 5;   // 5%
                if (speed == 2) compare = 50;  // 50%
                if (speed == 3) compare = 100; // 100%：满占空比

            }
        }
        Nixie(1,speed);         // 第 1 位数码管显示当前档位 0~3
    }
}


void Timer0_Routine(void) __interrupt (1) {
    // 方式2：TH0 → TL0 的自动重装由硬件完成，这里不用再写 TH0/TL0。
    counter++;
    if (counter==100) counter=0;
    // counter < compare 的格数输出高电平，高电平占空比 ≈ compare/100。
    if (counter <compare) {
        MOTOR = 1;
    } else {
        MOTOR = 0;
    }

}
