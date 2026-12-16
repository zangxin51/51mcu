/**蜂鸣器*/
#include <8052.h>
#include "delay.h"
#include "time0.h"

#define buzzer P2_5
unsigned int __code frequent_list[] =
{63777,63872,63969,64054,64140,64216,64291,64360,64426,64489,64547,64607,
64655,64704,64751,64795,64837,64876,64913,64948,64981,65012,65042,65070,
65095,65120,65144,65166,65186,65206,65225,65242,65259,65274,65289,65303};

unsigned char freSelect = 0;
void main() {
    timer0Init();
    while (1) {
        freSelect++;
        if (freSelect >= 36) {
            freSelect = 0;
        }
    }
}


void Timer0_Routine(void) __interrupt (1) {
    TH0 = frequent_list[freSelect] / 256;
    TL0 = frequent_list[freSelect] % 256;
    buzzer = !buzzer;
}