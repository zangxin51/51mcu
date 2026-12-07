/**************************************************************
 * 实验 13: LCD1602 各显示函数测试
 * ------------------------------------------------------------
 * 硬件: 数据线 P0.0~P0.7, RS=P2.6, RW=P2.5, EN=P2.7
 *
 * 依次测试:
 *   LCD_ShowChar      显示一个字符
 *   LCD_ShowString    显示字符串
 *   LCD_ShowNum       显示无符号十进制 (Length 只是位数, 超出的高位不显示)
 *   LCD_ShowSignedNum 显示带符号十进制 (会占 1 位显示 +/-)
 *   LCD_ShowHexNum    显示十六进制
 *   LCD_ShowBinNum    显示二进制
 *
 * 注意: 第 1 行 16 个字符, 写超了会被截断或回到行首, 排版要算好.
 **************************************************************/

#include <8052.h>
#include "LCD1602.h"

void main(void)
{
    LCD_Init();

    LCD_ShowChar(1, 1, 'A');            /* 第1行第1列: A */
    LCD_ShowString(1, 3, "Hello");      /* 第1行第3列: Hello */
    LCD_ShowNum(1, 9, 1234, 3);         /* 只显示后 3 位: 234 */
    LCD_ShowSignedNum(1, 13, -43, 2);   /* -43 */

    LCD_ShowHexNum(2, 1, 0xA8, 2);      /* 十六进制: A8 */
    LCD_ShowBinNum(2, 4, 0xAA, 8);      /* 二进制: 10101010 */

    while (1) {
        /* 显示完就不动了 */
    }
}
