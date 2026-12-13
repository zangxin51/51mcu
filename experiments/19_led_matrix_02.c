/**
 * 实验 19: 8×8 点阵屏 —— 抽成 MatrixLED 驱动（和 19_LED_MATRIX_01.c 同一张图）
 * ------------------------------------------------------------
 * 显示效果和 01 完全一样，区别只在"代码放哪儿"：
 *   01 把 595 的时序和列扫描都写在 main.c 里；
 *   这里把它们搬进 src/MatrixLED.c，main 只剩两个函数调用。
 * 这就是模块化：以后再换图案、换扫描速度，只改驱动，main 不用动。
 *
 * 硬件（同 01）：595 的 SER=P3.4、RCLK=P3.5、SRCLK=P3.6，OE 要由 J24 接 GND；
 *               列线（阴极）接 P0.7~P0.0，低电平点亮，老规矩换列前要消影。
 */
#include <8052.h>
#include "delay.h"
#include "MatrixLED.h"

void main(void) {
    // P0_1=0x00; //test
    // 初始化：把 595 的两根时钟线放到空闲电平（低），否则可能多移进来一位
    MatrixLED_init();
    // _74HC595_WriteByte(0xAA);
    // MatrixLED_ShowColum(0,0xf0);
    // 8 列轮着扫：每列一个字节（bit0 最上面一行，1 亮），靠视觉暂留成整屏
    while(1) {
        MatrixLED_ShowColum(0,0x3C);
        MatrixLED_ShowColum(1,0x42);
        MatrixLED_ShowColum(2,0xA9);
        MatrixLED_ShowColum(3,0x85);
        MatrixLED_ShowColum(4,0x85);
        MatrixLED_ShowColum(5,0xA9);
        MatrixLED_ShowColum(6,0x42);
        MatrixLED_ShowColum(7,0x3C);
    }
}
