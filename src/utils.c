  unsigned char crol(unsigned char c, unsigned char n) {
      n &= 0x07;              // 防止 n 超过 7
      return (c << n) | (c >> (8 - n));
  }

unsigned char cror(unsigned char c, unsigned char n) {
      n &= 0x07;
      return (c >> n) | (c << (8 - n));
  }