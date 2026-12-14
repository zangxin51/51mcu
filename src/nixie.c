#include<8052.h>
#include "delay.h"

static unsigned char SEG_CODE[] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F  // 9
};

void Nixie(unsigned char location,unsigned char number){
    switch (location)
    {
        case 1: P2_4=1;P2_3=1;P2_2=1;break;
        case 2: P2_4=1;P2_3=1;P2_2=0;break;
        case 3: P2_4=1;P2_3=0;P2_2=1;break;
        case 4: P2_4=1;P2_3=0;P2_2=0;break;
        case 5: P2_4=0;P2_3=1;P2_2=1;break;
        case 6: P2_4=0;P2_3=1;P2_2=0;break;
        case 7: P2_4=0;P2_3=0;P2_2=1;break;
        case 8: P2_4=0;P2_3=0;P2_2=0;break;
    }

    if (number <= 9)          /* unsigned char 不会小于 0, 只判断上界即可 */
    {
        P0=SEG_CODE[number];
    }
    // 清除幻影,使用静态时注释掉下面两行,动态数码管(多位)必须加上
    // Delay1ms(2);
    // P0=0x00;
}