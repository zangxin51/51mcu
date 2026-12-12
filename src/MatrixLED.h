#ifndef __MATRIXLED_H__
#define __MATRIXLED_H__
// 74HC595的控制引脚
// SDCC 里不能用 Keil 的 "sbit x = P3^5" 写法: P3_5 是 __sbit 变量而不是常量,
// 所以要用 __at 直接给出位地址 (P3 在 0xB0, P3^n 的地址就是 0xB0+n)
#define RCLK P3_5
#define SRCLK P3_6
#define SER P3_4
#define MATRIX_LED_PORT P0

void _74HC595_WriteByte(unsigned char byte);
void MatrixLED_ShowColum(unsigned char col,unsigned char data);
void MatrixLED_init();
#endif
