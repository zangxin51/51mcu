/**************************************************************
 * 实验 20: DS1302 可调时钟（按键设置时间）
 * ------------------------------------------------------------
 * 在 20_ds1302_01.c（只显示）的基础上加了两件事：
 *   1. 按键进入"设置模式"，用 K2/K3/K4 选位、加、减；
 *   2. 退出设置模式时把改好的时间写回 DS1302。
 *
 * 按键（K1~K4 接 P3.1/P3.0/P3.2/P3.3，getKey() 是"按下并松开后才返回"）：
 *   K1 = 1  切换 显示模式 / 设置模式（切换时都会把 DS1302_Time[] 写回芯片）
 *   K2 = 2  设置模式下：选中下一位（年→月→日→时→分→秒→年…）
 *   K3 = 3  选中位 +1，越界回绕（年 99→0，月 12→1，日 31→1…）
 *   K4 = 4  选中位 -1，0 再减会回到最大值（无符号 char 的 -1 就是 255）
 *
 * 显示（16 列两行）：
 *     26-12-13          07     年-月-日 + 星期
 *     13:18:50                 时:分:秒
 *   设置模式下，选中的那两位每 0.5 秒闪一次（Timer0 中断翻转 timeSetFlashFlag）。
 *
 * 几个关键点：
 * - DS1302_Time[] 是驱动里的全局数组，顺序 {年,月,日,时,分,秒,星期}，
 *   timeSelect 直接拿它当下标，所以 0=年、1=月、2=日、3=时、4=分、5=秒。
 * - 设置模式下芯片其实还在走，DS1302_Time[] 只是进模式那一刻的快照；
 *   退出时整体写回，所以在设置模式里磨蹭太久会把时钟拨回去。
 * - 星期寄存器不会跟着日期重算：改了日期以后星期就对不上了，
 *   只能等它自己每天午夜 +1 慢慢追平。
 * - DS1302 里存的是 BCD，驱动的 SetTime/ReadTime 负责十进制 <-> BCD 的转换，
 *   所以这里对 DS1302_Time[] 直接做加减就行。
 **************************************************************/
#include <8052.h>

#include "delay.h"
#include "DS1302.h"
#include "LCD1602.h"
#include "key.h"
#include "time0.h"

// keyNum: 1=切换模式(显示/设置时间) 2=选择设置位 3=增大设置位 4=减小设置位
// timeSelect: 0=年 1=月 2=日 3=时 4=分 5=秒（就是 DS1302_Time[] 的下标）
// mode: 0=显示模式，1=设置模式
unsigned char keyNum,mode,timeSelect;
// 设置时间时选中位闪烁用：Timer0 每 500ms 翻一次。
// 注意：它在中断里改、主循环里读，严格来说该加 volatile（否则编译器
// 可能把它缓存在寄存器里）；现在能闪是靠 SDCC 没做这种优化，属于隐患。
unsigned char timeSetFlashFlag;

void timeShow() {
    // 读 7 个寄存器，转成十进制放进 DS1302_Time[]
    DS1302_ReadTime();

    // 日期：年-月-日（第 3、6 列的 '-' 是 main 里画好的模板）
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
        // 选中下一位：0=年 1=月 2=日 3=时 4=分 5=秒，6 位循环
        timeSelect++;
        timeSelect%=6;
    }
    if (keyNum == 3) {
        // 选中位 +1
        DS1302_Time[timeSelect]++;
        // 越界回绕：先取一份当前值，下面逐项判断
        unsigned char year = DS1302_Time[0];
        unsigned char month = DS1302_Time[1];
        unsigned char date = DS1302_Time[2];
        if (DS1302_Time[0]>99) DS1302_Time[0] = 0; // 年：99 再加回到 00
        if (month>12) DS1302_Time[1] = 1; // 月：12 再加回到 1 月
        // 31 天的月份：日加到 32 就回到 1 号
        if (month == 1 || month == 3 || month == 5 || month == 7 || month == 8 || month == 10 || month == 12) {
            if (date >31) DS1302_Time[2] = 1;
        }
        // 30 天的月份：日加到 31 就回到 1 号
        if (month == 4 || month == 6 || month == 9 || month == 11) {
            if (date > 30) DS1302_Time[2] = 1;
        }
        // 二月：这里只按 year%4 判闰年，对 2000~2099 是对的
        //（世纪年 1900/2100 不闰，但这颗芯片的年份只有 00~99，碰不到）
        if (month == 2) {
            if (year %4 == 0) {
                if (date > 29) DS1302_Time[2] = 1;
            }else if (date > 28) DS1302_Time[2] = 1;
        }
        if (DS1302_Time[3]>23) DS1302_Time[3] = 0; // 时：23 再加回到 0 点
        if (DS1302_Time[4]>59) DS1302_Time[4] = 0; // 分：59 再加回到 0 分
        if (DS1302_Time[5]>59) DS1302_Time[5] = 0; // 秒：59 再加回到 0 秒

        // 说明：这些校验每次按键都跑一遍，不看"改的是哪一位"，所以
        // "1 月 31 日把月份 +1 到 2 月"也会顺手把 31 号纠正成 1 号。
        // 但 -1 的分支只判 date == 0，改月份/年份时不会纠正日期。
    }
    if (keyNum == 4) {
        // 选中位 -1
        DS1302_Time[timeSelect]--;
        // 下溢出校验：无符号 char 的 0-1 = 255，所以每个分支判 0 或 255
        unsigned char year = DS1302_Time[0];
        unsigned char month = DS1302_Time[1];
        unsigned char date = DS1302_Time[2];
        unsigned char hour = DS1302_Time[3];
        unsigned char minute = DS1302_Time[4];
        unsigned char second = DS1302_Time[5];
        if (year == 255) DS1302_Time[0] = 99;   // 年：00 再减回到 99
        if (month == 0) DS1302_Time[1] = 12;    // 月：1 月再减回到 12 月
        // 31 天的月份：日减到 0 就回到 31 号
        if (month == 1 || month == 3 || month == 5 || month == 7 || month == 8 || month == 10 || month == 12) {
            if (date == 0) DS1302_Time[2] = 31;
        }
        // 30 天的月份：日减到 0 就回到 30 号
        if (month == 4 || month == 6 || month == 9 || month == 11) {
            if (date == 0) DS1302_Time[2] = 30;
        }
        // 二月：按闰年决定 29 还是 28
        if (month == 2) {
            if (year %4 == 0) {
                if (date == 0) DS1302_Time[2] = 29;
            }else if (date == 0) DS1302_Time[2] = 28;
        }
        // 时分秒：0 再减回到各自的最大值
        if (hour == 255) DS1302_Time[3] = 23;
        if (minute == 255) DS1302_Time[4] = 59;
        if (second == 255) DS1302_Time[5] = 59;

        // 注意：这里只判"减到 0"（date == 0），所以如果 3 月 31 日按 K4
        // 把月份减到 2 月，日期会留在 31 —— 非法日期，手册说"非法的时间
        // 和日期输入导致未定义操作"。要补的话，改月份/年份时也得按当月
        // 天数夹一次。星期同理，不会自动重算。
    }
    // 选中位闪烁：timeSetFlashFlag=1 时把那两位显示成空格，=0 时显示数字。
    // 下面 6 组的坐标和 timeShow() 里完全对应，只是多了"是不是当前选中位"。
    // 0=年
    if (timeSelect == 0 && timeSetFlashFlag == 1) LCD_ShowString(1, 1, "  ");
    else  LCD_ShowNum(1, 1, DS1302_Time[0], 2);
    // 1=月
    if (timeSelect == 1 && timeSetFlashFlag == 1) LCD_ShowString(1, 4, "  ");
    else  LCD_ShowNum(1, 4, DS1302_Time[1], 2);
    // 2=日
    if (timeSelect == 2 && timeSetFlashFlag == 1) LCD_ShowString(1, 7, "  ");
    else  LCD_ShowNum(1, 7, DS1302_Time[2], 2);
    // 3=时
    if (timeSelect == 3 && timeSetFlashFlag == 1) LCD_ShowString(2, 1, "  ");
    else  LCD_ShowNum(2, 1, DS1302_Time[3], 2);
    // 4=分
    if (timeSelect == 4 && timeSetFlashFlag == 1) LCD_ShowString(2, 4, "  ");
    else  LCD_ShowNum(2, 4, DS1302_Time[4], 2);
    // 5=秒
    if (timeSelect == 5 && timeSetFlashFlag == 1) LCD_ShowString(2, 7, "  ");
    else  LCD_ShowNum(2, 7, DS1302_Time[5], 2);

    // 调试用：把 timeSelect 和闪烁标志显示在右下角，调通之后可以删掉
    // LCD_ShowNum(2,10,timeSelect,2);
    // LCD_ShowNum(2,13,timeSetFlashFlag,2);
}

void main() {
    LCD_Init();
    DS1302_Init();
    // 上电先写一次默认时间。注意这会覆盖纽扣电池走出来的时间，
    // 正式产品不应该这么干（实验 20 里也踩过这一点）。我知道,这个没有纽扣电池
    DS1302_SetTime();
    // 先把固定字符画好，后面只覆盖数字的位置
    LCD_ShowString(1,1,"  -  -");
    LCD_ShowString(2,1,"  :  :");
    // 1ms 定时器，这里只用来做闪烁
    timer0Init();

    while (1) {
        keyNum = getKey();              // 没按键时返回 0
        if (keyNum == 1) {
            // 把闪烁光标恢复 hour
            timeSelect = 0;
            // 切换 mode
            mode = mode ^ 0x01;
            // 每次切换都把 DS1302_Time[] 写回芯片：
            //   进设置模式时先写一次（把快照对齐到当前时间）；
            //   退出时把改好的值保存下去。
            // 隐患：设置模式里芯片还在走，改的却是这份快照，磨蹭太久
            //      再退出，时钟就会被拨回到进模式那一刻。
            DS1302_SetTime();
        }

        // 显示模式：只读芯片、只刷新 LCD
        // 设置模式：处理 K2/K3/K4，并让选中位闪烁
        switch (mode) {
            case 0: timeShow(); break;
            case 1: timeSet(); break;
        }
    }
}

// Timer0 每 1ms 进一次，数到 500 次（约 0.5s）翻转一次闪烁标志，
// 所以选中位是 1Hz 闪（亮 0.5s、灭 0.5s）。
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
