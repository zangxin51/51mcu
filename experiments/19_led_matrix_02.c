#include <8052.h>
#include "delay.h"
#include "MatrixLED.h"

void main(void) {
    // P0_1=0x00; //test
    SRCLK = 0;
    RCLK = 0;
    // _74HC595_WriteByte(0xAA);
    // MatrixLED_ShowColum(0,0xf0);
    while(1) {
        MatrixLED_ShowColum(0,0x3C);
        MatrixLED_ShowColum(1,0x42);
        MatrixLED_ShowColum(2,0xA9);
        MatrixLED_ShowColum(3,0x85);
        MatrixLED_ShowColum(4,0x85);
        MatrixLED_ShowColum(5,0xA9);
        MatrixLED_ShowColum(6,0x42);
        MatrixLED_ShowColum(7,0x3C);
    }
}

