#include "8052.h"
#include "delay.h"

/**
 *
 * @return 独立按键返回数值 0-5
 */
unsigned char getKey(void) {
    unsigned char keyNumber = 0;

    if (P3_1 == 0) {Delay1ms(20);while (P3_1==0); Delay1ms(20); keyNumber=1;}
    if (P3_0 == 0) {Delay1ms(20);while (P3_0==0); Delay1ms(20); keyNumber=2;}
    if (P3_2 == 0) {Delay1ms(20);while (P3_2==0); Delay1ms(20); keyNumber=3;}
    if (P3_3 == 0) {Delay1ms(20);while (P3_3==0); Delay1ms(20); keyNumber=4;}

    return keyNumber;
}
