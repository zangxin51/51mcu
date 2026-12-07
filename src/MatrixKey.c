#include <8052.h>
#include "delay.h"

/**
 * @brief 检测矩阵键盘按下的数字
 * @param none
 * @retval 返回按下的数字
 * 如果按键按住不放,数字不会更新, 当按下并释放按键后,返回按键码
 */
unsigned char matrixKey(void) {

    unsigned char keyNumber = 0;
    // p1的8个脚 set为1
    
    /**
     * 扫描第一列
     */
    P1 = 0xFF; 
    P1_3 = 0;
    // 检测k1是否被按下
    if(P1_7 == 0) {
        // 消抖
        Delay1ms(20);
        // 检测松手
        while (P1_7 == 0);
        Delay1ms(20);
        keyNumber = 1;
    }
    // 检测k5是否被按下
    if(P1_6 == 0) {Delay1ms(20);while (P1_6 == 0);Delay1ms(20);keyNumber = 5;}
    // 检测k9是否被按下
    if(P1_5 == 0) {Delay1ms(20);while (P1_5 == 0);Delay1ms(20);keyNumber = 9;}
    // 检测k13是否被按下
    if(P1_4 == 0) {Delay1ms(20);while (P1_4 == 0);Delay1ms(20);keyNumber = 13;}    

    /**
     * 扫描第2列
     */ 
    P1 = 0xFF;
    P1_2 = 0;
    if(P1_7 == 0) {Delay1ms(20);while (P1_7 == 0);Delay1ms(20);keyNumber = 2;} // k2
    if(P1_6 == 0) {Delay1ms(20);while (P1_6 == 0);Delay1ms(20);keyNumber = 6;}
    if(P1_5 == 0) {Delay1ms(20);while (P1_5 == 0);Delay1ms(20);keyNumber = 10;}
    if(P1_4 == 0) {Delay1ms(20);while (P1_4 == 0);Delay1ms(20);keyNumber = 14;}

    /**
     * 扫描第3列
     */ 
    P1 = 0xFF;
    P1_1 = 0;
    if(P1_7 == 0) {Delay1ms(20);while (P1_7 == 0);Delay1ms(20);keyNumber = 3;} 
    if(P1_6 == 0) {Delay1ms(20);while (P1_6 == 0);Delay1ms(20);keyNumber = 7;}
    if(P1_5 == 0) {Delay1ms(20);while (P1_5 == 0);Delay1ms(20);keyNumber = 11;}
    if(P1_4 == 0) {Delay1ms(20);while (P1_4 == 0);Delay1ms(20);keyNumber = 15;}

    /**
     * 扫描第4列
     */
    P1 = 0xFF;
    P1_0 = 0;
    if(P1_7 == 0) {Delay1ms(20);while (P1_7 == 0);Delay1ms(20);keyNumber = 4;} 
    if(P1_6 == 0) {Delay1ms(20);while (P1_6 == 0);Delay1ms(20);keyNumber = 8;}
    if(P1_5 == 0) {Delay1ms(20);while (P1_5 == 0);Delay1ms(20);keyNumber = 12;}
    if(P1_4 == 0) {Delay1ms(20);while (P1_4 == 0);Delay1ms(20);keyNumber = 16;}

    P1 = 0xFF;          /* 恢复 P1, 不要一直把某一列拉低 */

    return keyNumber;
}