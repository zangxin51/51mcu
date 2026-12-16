/**蜂鸣器
 * 小星星音乐
 */
#include <8052.h>
#include "delay.h"
#include "time0.h"


#define buzzer P2_5
unsigned int __code frequent_list[] =
// 0表示休止符
// 1 1# 2 2# 3 4 4# 5 5# 6 6# 7
{0,
63777,63872,63969,64054,64140,64216,64291,64360,64426,64489,64547,64607,
64655,64704,64751,64795,64837,64876,64913,64948,64981,65012,65042,65070,
65095,65120,65144,65166,65186,65206,65225,65242,65259,65274,65289,65303};

#define SPEED 500
unsigned char Music[] ={
    13, 4,
    13, 4,
    20, 4,
    20, 4,
    22, 4,
    22, 4,
    20, 8,
    0,4,
    18, 4,
    18, 4,
    17, 4,
    17, 4,
    15, 4,
    15, 4,
    13, 8,
    0xff /*终止判断*/
};

unsigned char freSelect,MusicSelect = 0;
void main() {
    timer0Init();
    while (1) {
        if (Music[MusicSelect] != 0xff) {
            freSelect = Music[MusicSelect];
            MusicSelect++;
            Delay1ms(SPEED/4*Music[MusicSelect]);
            MusicSelect++;
            TR0 = 0;
            Delay1ms(5);
            TR0 = 1;
        } else {
            TR0 = 0;
            while (1);
        }

    }
}


void Timer0_Routine(void) __interrupt (1) {
    if (freSelect) {/*0代表休止符,休止符不执行*/
        TH0 = frequent_list[freSelect] / 256;
        TL0 = frequent_list[freSelect] % 256;
        buzzer = !buzzer;
    }

}