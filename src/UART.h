#ifndef __UART_H__
#define __UART_H__

/* 串口驱动(中断方式)
 *   UART_Init        初始化并打开串口中断
 *   UART_SendByte    把字节丢进发送缓冲, 立刻返回(真正发送由中断完成)
 *   UART_SendString  发字符串
 *   UART_ReadChar    从接收缓冲取一个字节, 有数据返回 1, 没有返回 0
 */
void UART_Init(void);
void UART_SendByte(unsigned char c);
void UART_SendString(const char *s);
unsigned char UART_ReadChar(unsigned char *c);

/* ===== 中断函数原型(SDCC 的坑, 千万别删) =====
 * SDCC 只在"包含 main() 的那个源文件"里生成中断向量表, 而且要看到
 * 中断函数的原型才知道该往向量里填谁.
 * 本头文件被 main.c 包含, 所以原型放在这里, 向量表才会出现在 0x0023.
 * 删掉这一行: 编译照样通过, 但中断永远不触发(串口一个字节都收不到).
 */
void UART_ISR(void) __interrupt(4);

#endif
