#include <8052.h>

#include "delay.h"
#include "DS1302.h"
#include "LCD1602.h"
#include "key.h"
#include "time0.h"

// keyNum: 1=切换模式(显示/设置时间) 2=选择设置位 3=增大设置位 4=减小设置位
// timeSelect: 0-5: 选择年月日,时分秒
// mode: 切换模式(显示/设置时间)变量
unsigned char keyNum,mode,timeSelect;
// 设置时间光标闪烁
unsigned char timeSetFlashFlag;

void timeShow() {
    // 读 7 个寄存器，转成十进制放进 DS1302_Time[]
    DS1302_ReadTime();

    // 日期：年-月-日（第 3、6 列的 '-' 是上面画好的模板）
    LCD_ShowNum(1,1,DS1302_Time[0],2);
    LCD_ShowNum(1,4,DS1302_Time[1],2);
    LCD_ShowNum(1,7,DS1302_Time[2],2);

    // DS1302 只要求 1~7 连续，哪天真值由用户自己定；本实验里 7 = 周日。
    LCD_ShowNum(1,15,DS1302_Time[6],2);

    // 时间：时:分:秒
    LCD_ShowNum(2,1,DS1302_Time[3],2);
    LCD_ShowNum(2,4,DS1302_Time[4],2);
    LCD_ShowNum(2,7,DS1302_Time[5],2);
}

void timeSet() {
    if (keyNum == 2) {
        // 选择要设置的时间,0=秒,1=分 2=时 3=天 4=月 5=年
        timeSelect++;
        timeSelect%=6;
    }
    if (keyNum == 3) {
        // 增加选择时间位
        DS1302_Time[timeSelect]++;
        // param check
        unsigned char year = DS1302_Time[0];
        unsigned char month = DS1302_Time[1];
        unsigned char date = DS1302_Time[2];
        if (DS1302_Time[0]>99) DS1302_Time[0] = 0; // year
        if (month>12) DS1302_Time[1] = 1; // month 大于12回到1月
        // month && date 月份判断31天
        if (month == 1 || month == 3 || month == 5 || month == 7 || month == 8 || month == 10 || month == 12) {
            if (date >31) DS1302_Time[2] = 1;
        }
        // 年份30天是否溢出
        if (month == 4 || month == 6 || month == 9 || month == 11) {
            if (date > 30) DS1302_Time[2] = 1;
        }
        // 闰年二月
        if (month == 2) {
            if (year %4 == 0) {
                if (date > 29) DS1302_Time[2] = 1;
            }else if (date > 28) DS1302_Time[2] = 1;
        }
        if (DS1302_Time[3]>23) DS1302_Time[3] = 0; // hour
        if (DS1302_Time[4]>59) DS1302_Time[4] = 0; // min
        if (DS1302_Time[5]>59) DS1302_Time[5] = 0; // second
    }
    if (keyNum == 4) {
        DS1302_Time[timeSelect]--;
        // param check 校验参数下溢出, 注意: 无符号数字时 -1 = 255
        unsigned char year = DS1302_Time[0];
        unsigned char month = DS1302_Time[1];
        unsigned char date = DS1302_Time[2];
        unsigned char hour = DS1302_Time[3];
        unsigned char minute = DS1302_Time[4];
        unsigned char second = DS1302_Time[5];
        if (year == 255) DS1302_Time[0] = 99;
        if (month == 0) DS1302_Time[1] = 12; // 月份=0,回到12
        // month && date 月份判断31天
        if (month == 1 || month == 3 || month == 5 || month == 7 || month == 8 || month == 10 || month == 12) {
            if (date == 0) DS1302_Time[2] = 31;
        }
        // 年份30天是否溢出
        if (month == 4 || month == 6 || month == 9 || month == 11) {
            if (date == 0) DS1302_Time[2] = 30;
        }
        // 闰年二月
        if (month == 2) {
            if (year %4 == 0) {
                if (date == 0) DS1302_Time[2] = 29;
            }else if (date == 0) DS1302_Time[2] = 28;
        }
        // 时分秒
        if (hour == 255) DS1302_Time[3] = 23;
        if (minute == 255) DS1302_Time[4] = 59;
        if (second == 255) DS1302_Time[5] = 59;
    }
    // 选中位闪烁
    // 闪烁 hour
    if (timeSelect == 0 && timeSetFlashFlag == 1) LCD_ShowString(1, 1, "  ");
    else  LCD_ShowNum(1, 1, DS1302_Time[0], 2);
    if (timeSelect == 1 && timeSetFlashFlag == 1) LCD_ShowString(1, 4, "  ");
    else  LCD_ShowNum(1, 4, DS1302_Time[1], 2);
    if (timeSelect == 2 && timeSetFlashFlag == 1) LCD_ShowString(1, 7, "  ");
    else  LCD_ShowNum(1, 7, DS1302_Time[2], 2);
    if (timeSelect == 3 && timeSetFlashFlag == 1) LCD_ShowString(2, 1, "  ");
    else  LCD_ShowNum(2, 1, DS1302_Time[3], 2);
    if (timeSelect == 4 && timeSetFlashFlag == 1) LCD_ShowString(2, 4, "  ");
    else  LCD_ShowNum(2, 4, DS1302_Time[4], 2);
    if (timeSelect == 5 && timeSetFlashFlag == 1) LCD_ShowString(2, 7, "  ");
    else  LCD_ShowNum(2, 7, DS1302_Time[5], 2);

    // // 更新显示
    // // 日期：年-月-日（第 3、6 列的 '-' 是上面画好的模板）
    // LCD_ShowNum(1,1,DS1302_Time[0],2);
    // LCD_ShowNum(1,4,DS1302_Time[1],2);
    // LCD_ShowNum(1,7,DS1302_Time[2],2);
    //
    // // DS1302 只要求 1~7 连续，哪天真值由用户自己定；本实验里 7 = 周日。
    // LCD_ShowNum(1,15,DS1302_Time[6],2);
    //
    // // 时间：时:分:秒
    // LCD_ShowNum(2,1,DS1302_Time[3],2);
    // LCD_ShowNum(2,4,DS1302_Time[4],2);
    // LCD_ShowNum(2,7,DS1302_Time[5],2);

    // 显示timeSelect,调试用
    LCD_ShowNum(2,10,timeSelect,2);
    // 显示timeSetFlashFlag 显示
    LCD_ShowNum(2,13,timeSetFlashFlag,2);
}

void main() {
    LCD_Init();
    DS1302_Init();
    DS1302_SetTime();
    LCD_ShowString(1,1,"  -  -");
    LCD_ShowString(2,1,"  :  :");
    timer0Init();

    while (1) {
        keyNum = getKey();
        if (keyNum == 1) {
            // 切换mode
            mode = mode ^ 0x01;
            DS1302_SetTime();
        }

        switch (mode) {
            case 0: timeShow(); break;
            case 1: timeSet(); break;
        }
    }
}

void Timer0_Routine(void) __interrupt (1) {
    static unsigned int T0Counter;
    TH0 = 64614 / 256;
    TL0 = 64614 % 256;
    T0Counter++;
    if (T0Counter > 500)
    {
        T0Counter = 0;
        timeSetFlashFlag = !timeSetFlashFlag;
    }
}
