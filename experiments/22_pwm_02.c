/**************************************************************
 * 实验 22: PWM —— 按键调速（Timer0 方式1，16 位软件重装）
 * ------------------------------------------------------------
 * 现象：MOTOR（P1.0）输出 PWM。按 K1 一次，第 1 位数码管显示 1，
 *       compare=5，高电平占空比约 5%；再按依次显示 2、3、0，
 *       对应 compare=50、100、0（50%、100%、停止）。
 *       只有 K1 会响应，getKey() 返回的 2~4 没用到。
 *
 * 定时器节拍（11.0592MHz / 12 = 921600 次/秒）：
 *   要 100us 需要 921600 × 0.0001 ≈ 92.16 → 取 92 个计数
 *   方式1 是 16 位：初值 = 65536 - 92 = 65444 = 0xFFA4
 *   TH0 = 0xFF，TL0 = 0xA4
 *   → 一次溢出约 99.83us，约 10kHz（这是中断/计数节拍）
 *   counter 从 0 数到 99 是一整个 PWM 周期：
 *   100 × 99.83us ≈ 9.98ms → 标称 PWM 频率约 100Hz
 *   注意：10kHz 是中断节拍，不是 PWM 频率！
 *
 * 踩过的坑（实测）：
 *   1. 原来在中断里写 counter %= 100;
 *      因为 unsigned char 会先提升成 int，SDCC 调 __modsint 库函数，
 *      中断从入口到返回约 166us，超过 100us 的节拍，PWM 实测只有
 *      60.2Hz（16.6ms）。后来改成下面的 if 回绕才消掉这个取模。
 *   2. 改成 if 回绕后，中断短了，但方式1 仍是溢出后才靠软件重装初值，
 *      从溢出到写回 TL0 晚的几个机器周期会算进下一轮，实测约 11ms
 *      （约 90Hz），还是比理论 10ms 长一点。要更准用方式2自动重装，
 *      见 22_pwm_03.c。
 *   3. 不要把中断服务程序写得太长：它必须在下一次溢出前返回。
 *
 * 引脚：MOTOR = P1.0；P1 口也接矩阵键盘，不能同时用矩阵键盘。
 **************************************************************/
#include <8052.h>
#include "key.h"
#include "nixie.h"

#define MOTOR P1_0

// counter 在中断里自增、compare 在主循环里改：共享变量加 volatile，
// 让编译器每次都老老实实读写内存，不从寄存器里读旧值。
volatile unsigned char counter, compare;

// 按键调速：keyNum 是 getKey() 的返回值，speed 是 0~3 档
unsigned char keyNum,speed;

void timer0InitFormotor(void) {
    TMOD = (TMOD & 0xF0) | 0x01;   /* 定时器0 方式1(16位); 高4位保留, 不动定时器1 */
    // 65536 - 92 = 65444：用除法和取余拆成高、低两个字节
    TH0 = 65444 / 256;
    TL0 = 65444 % 256;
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
                speed%=4;       // 0→1→2→3→0 循环；在 main 里用 % 不影响中断节拍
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
    // 方式1：没有硬件自动重装，每次进中断都要手动把初值写回 TH0/TL0。
    TH0 = 65444 / 256;
    TL0 = 65444 % 256;
    counter++;
    // 这里是关键：原来写 counter %= 100;，SDCC 会调用 __modsint 库函数，
    // 中断超时就丢失节拍。改成“到 100 就回 0”，只多一次比较和赋值。
    // 理论：100us × 100 = 10ms。实际约 11ms，差的正是软件重装初值的延迟。
    // 想要更准的 10ms，用方式2自动重装，见 22_pwm_03.c。
    if (counter==100) counter=0;
    // counter < compare 的格数输出高电平，高电平占空比 ≈ compare/100。
    if (counter <compare) {
        MOTOR = 1;
    } else {
        MOTOR = 0;
    }

}
