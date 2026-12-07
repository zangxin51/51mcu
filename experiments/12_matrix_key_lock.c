/**************************************************************
 * 实验 12: 矩阵键盘密码锁
 * ------------------------------------------------------------
 * 规则:
 *   S1~S9, S10  => 输入数字 0~9 (S10 当 0 用)
 *   S11         => 确认, 密码正确显示 OK, 否则显示 ERR
 *   S12         => 取消, 清空重输
 *   密码         => 2345 (写死在程序里)
 *
 * 关键:
 *   password *= 10;      // 已输入的密码整体左移一位
 *   password += keyNum % 10;   // keyNum=10 时取 0, 正好当数字 0
 *   count < 4            // 最多输 4 位
 **************************************************************/

#include <8052.h>
#include "LCD1602.h"
#include "MatrixKey.h"

#define PASSWORD    2345        /* 正确的密码 */

unsigned char keyNum = 0;
unsigned int  password = 0;     /* 当前输入的密码 */
unsigned char count = 0;        /* 已输入几位 */

void main(void)
{
    LCD_Init();
    LCD_ShowString(1, 1, "Password:");

    while (1) {
        keyNum = matrixKey();
        if (keyNum == 0) {
            continue;           /* 没有按键, 继续等 */
        }

        if (keyNum <= 10) {                     /* 数字键 */
            if (count < 4) {
                password = password * 10 + (keyNum % 10);
                count++;
            }
            LCD_ShowNum(2, 1, password, 4);
        } else if (keyNum == 11) {              /* 确认 */
            if (password == PASSWORD) {
                LCD_ShowString(1, 14, "OK ");
            } else {
                LCD_ShowString(1, 14, "ERR");
            }
            password = 0;
            count = 0;
            LCD_ShowNum(2, 1, password, 4);
        } else if (keyNum == 12) {              /* 取消 */
            password = 0;
            count = 0;
            LCD_ShowNum(2, 1, password, 4);
            LCD_ShowString(1, 14, "   ");
        }
    }
}
