/**
 * 点阵屏
 */
#include <8052.h>
#include "delay.h"
// 74HC595的控制引脚
// SDCC 里不能用 Keil 的 "sbit x = P3^5" 写法: P3_5 是 __sbit 变量而不是常量,
// 所以要用 __at 直接给出位地址 (P3 在 0xB0, P3^n 的地址就是 0xB0+n)
#define RCLK P3_5  
#define SRCLK P3_6
#define SER P3_4
#define MATRIX_LED_PORT P0


void _74HC595_WriteByte(unsigned char byte){
    unsigned char i;
    for (i=0;i<8;i++) {
        SER = byte &(0x80>>i);
        // 上升沿
        SRCLK = 1;
        SRCLK = 0;
    }
    // 上升沿锁存器输出
    RCLK =1;
    RCLK = 0;
}

/**
 *
 * 按列扫描 显示点阵LED一列数据
 *
 * @param col 点阵的列,取值范围:0-7,0在最左边
 * @param data 选择列显示的数据,高位在上面,控制这一列的led阳极电平
 */
void MatrixLED_ShowColum(unsigned char col,unsigned char data) {
    _74HC595_WriteByte(data);
    // 取反是因为P0接的是二极管阴极
    // 从左到右 p27是点阵第一列
    MATRIX_LED_PORT = ~(0x80>>col);
    Delay1ms(1);
    MATRIX_LED_PORT=0xFF;
}

void main(void) {
    // P0_1=0x00; //test
    SRCLK = 0;
    RCLK = 0;
    // _74HC595_WriteByte(0xAA);
    // MatrixLED_ShowColum(0,0xf0);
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