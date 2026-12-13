/**
 * 实验 19: 8×8 点阵屏 —— 74HC595 行驱动 + P0 列扫描
 * 点阵屏
 *
 * 硬件（详见 AGENTS.md 第 6 节）：
 *   - 8 根行线 K1~K8（阳极）由 74HC595 的 Q0~Q7 驱动，高电平点亮；
 *   - 8 根列线 A1~A8（阴极）接 P0.7~P0.0，低电平点亮；
 *   - 595 用三根线：SER=P3.4 数据、SRCLK=P3.6 移位时钟、RCLK=P3.5 锁存；
 *   - 595 的 OE 必须由 J24 跳线接 GND 才输出，SRCLR 接 VCC。
 *
 * 扫描思路：任何时刻只点亮一列，8 列轮流来，靠人眼视觉暂留看成整屏。
 *   每列亮 1ms，转一圈 8ms（约 125Hz），看不出闪。
 *   换列之前先把 P0 拉成 0xFF（全灭）消影，否则上一列会拖到下一列上。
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


static void _74HC595_WriteByte(unsigned char byte){
    unsigned char i;
    for (i=0;i<8;i++) {
        // 595 是"串行进、并行出"：第一个送出去的位最后停在 Q7，
        // 所以要从最高位 0x80 开始往下移
        SER = byte &(0x80>>i);
        // 上升沿
        // 这个上升沿把 SER 上的电平移进 595 的移位寄存器
        SRCLK = 1;
        SRCLK = 0;
    }
    // 上升沿锁存器输出
    // 8 位移完，再打一个 RCLK 上升沿，数据才从移位寄存器搬到 Q0~Q7 上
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
static void MatrixLED_ShowColum(unsigned char col,unsigned char data) {
    // 先把这一列的 8 行数据串进 595（1 亮 0 灭）
    _74HC595_WriteByte(data);
    // 取反是因为P0接的是二极管阴极
    // 从左到右 p27是点阵第一列
    // 0x80>>col 选中的那一位是 1，取反后变成 0，对应列被拉低，这一列才亮；
    // 其余 7 列是全 1（高电平），阴极不导通，所以不亮
    MATRIX_LED_PORT = ~(0x80>>col);
    Delay1ms(1);
    // 消影：先让 8 列全灭，再等下一次循环点亮下一列
    MATRIX_LED_PORT=0xFF;
}

void main(void) {
    // P0_1=0x00; //test
    SRCLK = 0;
    RCLK = 0;
    // _74HC595_WriteByte(0xAA);
    // MatrixLED_ShowColum(0,0xf0);
    // 8 列轮着扫，每个数是一列的 8 行数据（bit0 最上面，1 亮 0 灭）
    // 改这几个字节就能换图案：8 个数拼起来就是一张 8x8 的图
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
