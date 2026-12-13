#ifndef __DS1302_H__
#define __DS1302_H__

/* 注意：这两个函数搬的是芯片里的**原始字节**，时间是 BCD 码，不是十进制。
 *   读回来 0x59 表示 59 秒（不是 89）：
 *       dec = (bcd >> 4) * 10 + (bcd & 0x0F)
 *   要写回去就反着来：
 *       bcd = (dec / 10) << 4 | (dec % 10)
 * 另外：秒寄存器 bit7 是 CH（停振标志），小时寄存器 bit7 是 12/24 制标志，
 * 换算前要先 & 0x7F / & 0x3F；星期寄存器 1~7 是普通数字，不是 BCD。 */

void DS1302_Init();
void DS1302_WriteByte(unsigned char Command,unsigned char Data);
unsigned char DS1302_ReadByte(unsigned char Command);
void DS1302_ReadTime();
void DS1302_SetTime();
extern unsigned char DS1302_Time[];

#endif
