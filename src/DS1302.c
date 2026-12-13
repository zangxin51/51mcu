#include <8052.h>
#include "utils.h"

#define DS1302_CE P3_5
#define DS1302_IO P3_4
#define DS1302_SCLK P3_6

//定义write的地址,注意到 read地址=write+1 read = write | 0x01
#define DS1302_SECOND 0x80
#define DS1302_MINUTE 0x82
#define DS1302_HOUR 0x84
#define DS1302_DATE 0x86
#define DS1302_MONTH 0x88
#define DS1302_DAY 0x8A
#define DS1302_YEAR 0x8C
#define DS1302_WP 0x8E

// 定义时间 2026 12-13 13:18:50 sun
unsigned char DS1302_Time[] = {26,12,13,13,18,50,7};

void DS1302_Init() {
    DS1302_CE = 0;
    DS1302_SCLK = 0;
}

void DS1302_WriteByte(unsigned char Command,unsigned char Data) {
    // 写入开始,CE置为1
    DS1302_CE = 1;
    unsigned char i;
    // 送入命令
    for (i=0;i<8;i++) {
        // 从低位到高位给数据
        DS1302_IO = Command & (0x01 << i);
        // 给给一个上升沿
        DS1302_SCLK = 1;
        DS1302_SCLK = 0;
    }
    // 送入数据
    for (i=0;i<8;i++) {
        // 从低位到高位给数据
        DS1302_IO = Data & (0x01 << i);
        // 给给一个上升沿
        DS1302_SCLK = 1;
        DS1302_SCLK = 0;
    }
    // CE置位0,写入结束
    DS1302_CE = 0;
}

unsigned char DS1302_ReadByte(unsigned char Command) {
    //定义write的地址,注意到 read地址=write+1 read = write | 0x01
    Command |= 0x01;
    // CE = 1,开始读取
    DS1302_CE = 1;
    unsigned char i;
    // 送入命令
    for (i=0;i<8;i++) {
        // 从低位到高位给数据, 先往IO写数据,在给上升沿
        DS1302_IO = Command & (0x01 << i);
        // 给给一个上升沿
        DS1302_SCLK = 0;
        DS1302_SCLK = 1;
    }
    // 读取数据,要用下降沿时钟
    // 用来返回数据
    unsigned char data=0x00;
    for (i=0;i<8;i++) {
        // 先给上升沿,在读取IO
        DS1302_SCLK = 1;
        DS1302_SCLK = 0;
        data = data | (DS1302_IO << i);
    }
    // 这里必须把IO置位0, 否则会在 255和秒的实际数字跳来跳去
    DS1302_IO = 0;
    // 读取结束
    DS1302_CE = 0;
    return data;
}

// 设置时间,把数组DS1302_Time写入到DS1302寄存器里面
void DS1302_SetTime() {
    //关闭写保护
    DS1302_WriteByte(DS1302_WP,0x00);
    //写入要把10进制变成BDC码
    DS1302_WriteByte(DS1302_YEAR,dec2Bcd(DS1302_Time[0]));
    DS1302_WriteByte(DS1302_MONTH,dec2Bcd(DS1302_Time[1]));
    DS1302_WriteByte(DS1302_DATE,dec2Bcd(DS1302_Time[2]));
    DS1302_WriteByte(DS1302_HOUR,dec2Bcd(DS1302_Time[3]));
    DS1302_WriteByte(DS1302_MINUTE,dec2Bcd(DS1302_Time[4]));
    DS1302_WriteByte(DS1302_SECOND,dec2Bcd(DS1302_Time[5]));
    DS1302_WriteByte(DS1302_DAY,dec2Bcd(DS1302_Time[6]));
    // 打开写保护
    DS1302_WriteByte(DS1302_WP,0x80);

}

// 读取时间到 DS1302_Time数组
void DS1302_ReadTime() {
    DS1302_Time[0] = bcd2Dec(DS1302_ReadByte(DS1302_YEAR));
    DS1302_Time[1] = bcd2Dec(DS1302_ReadByte(DS1302_MONTH));
    DS1302_Time[2] = bcd2Dec(DS1302_ReadByte(DS1302_DATE));
    DS1302_Time[3] = bcd2Dec(DS1302_ReadByte(DS1302_HOUR));
    DS1302_Time[4] = bcd2Dec(DS1302_ReadByte(DS1302_MINUTE));
    DS1302_Time[5] = bcd2Dec(DS1302_ReadByte(DS1302_SECOND));
    DS1302_Time[6] = bcd2Dec(DS1302_ReadByte(DS1302_DAY));
}
