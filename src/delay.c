/**
 * 延时函数
 * @param _ms 毫秒
 */
void Delay1ms(unsigned int _ms)     //@11.0592MHz
{
    unsigned char i, j;

    while (_ms--)
    {
        i = 2;
        j = 199;
        do
        {
            while (--j);
        } while (--i);
    }
}