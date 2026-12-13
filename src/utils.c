unsigned char crol(unsigned char c, unsigned char n) {
    n &= 0x07; // 防止 n 超过 7
    return (c << n) | (c >> (8 - n));
}

unsigned char cror(unsigned char c, unsigned char n) {
    n &= 0x07;
    return (c >> n) | (c << (8 - n));
}


// BCD code to Decimal(base-10) 8bit
unsigned char bcd2Dec(unsigned char bcd) {
    return (bcd >> 4) * 10 + (bcd & 0x0f);
}

// Decimal to BCD code
unsigned char dec2Bcd(unsigned char dec) {
    return ((dec/10)<<4) | (dec%10);
}