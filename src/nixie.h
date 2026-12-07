/**
 * 动态数码管驱动 (普中 51 开发板)
 *
 * 硬件: P0 = 段选 a~g,dp (经 74HC245 驱动)
 *       P2.4/P2.3/P2.2 = 74HC138 的 C/B/A, 选择 8 个数码管中的哪一个
 * 用法: Nixie(位置 1~8, 数字 0~9)
 *
 * 注意: 函数体在 src/nixie.c 里, 头文件只放声明 ——
 *       否则每个 include 它的 .c 都会生成一份函数, 链接时报重复定义
 */
#ifndef __NIXIE_H__
#define __NIXIE_H__

void Nixie(unsigned char location, unsigned char number);

#endif
