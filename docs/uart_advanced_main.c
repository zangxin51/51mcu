/* ============================================================
 * 【进阶版】中断 + 环形缓冲区 + 命令行
 * 这个文件不参与编译, 只是留档。想换回这个版本:
 *     cp docs/uart_advanced_main.c src/main.c
 * ============================================================ */

/**************************************************************
 *  普中 51A2 (STC89C52RC @ 11.0592MHz) 串口通信测试
 *
 *  硬件连接:
 *    1. USB 线插板子上的 USB 口(板载 CH340)
 *    2. 用黄色跳线帽把 P5 端子的 1-2、3-4 短接
 *       (即 CH340 的 TXD/RXD 接到单片机的 P3.0/P3.1)
 *    3. 板上 K1/K2 独立按键也接在 P3.1/P3.0 上, 测串口时不要按
 *
 *  功能:
 *    - 上电后主动发送一行欢迎信息
 *    - 收到的每个字符原样回显(echo)
 *    - 以回车/换行结束的一行当作命令, 支持:
 *        help / ?   显示帮助
 *        info       显示晶振、波特率、TH1 等寄存器
 *        ping       回复 pong
 *        hex        发送 0x00~0xFF 十六进制表(测试 HEX 显示)
 *    - 收发都走"中断 + 环形缓冲区", 主循环不会因为等串口而卡住
 *    - P2 上的 8 个 LED 用二进制显示"已收到的字节数"(每收一个字节 +1),
 *      这样板子上也能直接看到串口在动
 *      原理图: VCC -> LED -> RP9/RP10(471) -> P2.0~P2.7, 所以是低电平点亮,
 *      D1 是最低位, CRLF 的 \r\n 只算一个字节
 *
 *  注意: 这一版没有驱动 LCD1602。LCD 的 RS/RW/EN 接在 P2.5~P2.7,
 *        如果插着 LCD 又想用 LED 计数, 请把下面的 LED_METER 改成 0。
 *
 *  波特率计算(串口方式1, 定时器1方式2):
 *        baud = (2^SMOD / 32) * (Fosc / 12) / (256 - TH1)
 *    本程序取 SMOD = 0, 于是 TH1 = 256 - Fosc / (384 * baud)
 *    11.0592MHz 下:  1200 -> 0xE8   2400 -> 0xF4
 *                    4800 -> 0xFA   9600 -> 0xFD
 *    12MHz 晶振跑 9600 有约 8.5% 误差, 容易乱码, 建议用 11.0592MHz
 **************************************************************/

#include <8052.h>

/* ==================== 用户配置 ==================== */
#define FOSC            11059200UL  /* 板载晶振频率 */
#define BAUD            9600        /* 目标波特率, 要和串口助手一致 */

#define RX_BUF_SIZE     64u         /* 接收缓冲区, 必须是 2 的幂 */
#define TX_BUF_SIZE     64u         /* 发送缓冲区, 必须是 2 的幂 */
#define LINE_MAX        32u         /* 命令行最大长度 */

/* 板载 LED 计数显示: 1=开启, 0=关闭(接了 LCD1602 时建议关掉, 它们抢 P2) */
#define LED_METER       1

/* SMOD = 0 时的定时器1重装值 */
#define TH1_VAL         ((unsigned char)(256UL - FOSC / (384UL * BAUD)))

/* ==================== 缓冲区 ====================
 * 读写缓冲放在片内扩展 RAM(__xdata)里:
 *   STC89C52RC 是 512B RAM = 256B 内部 RAM + 256B 片内扩展 RAM(MOVX 访问);
 *   内部 RAM 要留给栈和 LCD 等模块的变量, 128 字节收发缓冲放扩展 RAM,
 *   给内部 RAM 留空间(否则链接会报 DSEG 空间不足)
 */
static volatile __xdata unsigned char rx_buf[RX_BUF_SIZE];
static volatile unsigned char rx_head = 0;   /* 中断写 */
static volatile unsigned char rx_tail = 0;   /* 主循环读 */

static volatile __xdata unsigned char tx_buf[TX_BUF_SIZE];
static volatile unsigned char tx_head = 0;   /* 主循环写 */
static volatile unsigned char tx_tail = 0;   /* 中断读 */
static volatile unsigned char tx_busy = 0;   /* 1: 正在发送, 0: 发送器空闲 */

static char rx_line[LINE_MAX];               /* 命令行拼装缓冲 */
static unsigned int rx_total = 0;            /* 已收到的字节数, 给 LED 用 */

static const char HEX_CHARS[] = "0123456789ABCDEF";

/* ==================== 串口初始化 ==================== */
void UART_Init(void)
{
    SCON = 0x50;                     /* SM0=0,SM1=1 方式1(8位UART); REN=1 允许接收 */
    PCON &= 0x7F;                    /* SMOD=0, 波特率不加倍 */
    TMOD = (TMOD & 0x0F) | 0x20;     /* 定时器1 方式2: 8位自动重装, 只用于产生波特率 */
    TH1 = TH1_VAL;
    TL1 = TH1_VAL;
    TR1 = 1;                         /* 启动定时器1 */

    TI = 0;
    RI = 0;
    ES = 1;                          /* 允许串口中断 */
    EA = 1;                          /* 开总中断 */
}

/* ==================== 串口中断 ====================
 * 中断号 4 = 串口中断(发送完成 TI + 收到数据 RI 共用)
 * 注意: 进中断后必须自己清 TI/RI, 否则会一直重复进中断
 */
void UART_ISR(void) __interrupt(4)
{
    unsigned char c;
    unsigned char next;

    if (TI) {
        TI = 0;
        if (tx_tail != tx_head) {    /* 队列里还有数据, 继续发 */
            SBUF = tx_buf[tx_tail];
            tx_tail = (unsigned char)((tx_tail + 1) & (TX_BUF_SIZE - 1));
        } else {
            tx_busy = 0;             /* 发完了, 下次可以直接写 SBUF */
        }
    }

    if (RI) {
        c = SBUF;                    /* 读 SBUF 即可清 RI, 再手动清一次更保险 */
        RI = 0;
        next = (unsigned char)((rx_head + 1) & (RX_BUF_SIZE - 1));
        if (next != rx_tail) {       /* 缓冲区没满才保存, 满了就丢弃 */
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
}

/* ==================== 发送 ==================== */
void UART_PutChar(unsigned char c)
{
    unsigned char next;

    /* 缓冲区满就等中断把数据发出去(9600bps 下一字节约 1ms) */
    do {
        next = (unsigned char)((tx_head + 1) & (TX_BUF_SIZE - 1));
    } while (next == tx_tail);

    EA = 0;                          /* 临界区: 别让中断插进来改 head/busy */
    if (tx_busy) {                   /* 正在发: 排进队列 */
        tx_buf[tx_head] = c;
        tx_head = next;
    } else {                         /* 空闲: 直接启动第一字节 */
        tx_busy = 1;
        SBUF = c;
    }
    EA = 1;
}

void UART_PutString(const char *s)
{
    while (*s) {
        UART_PutChar((unsigned char)(*s));
        s++;
    }
}

void UART_PutHexByte(unsigned char v)
{
    UART_PutChar((unsigned char)HEX_CHARS[v >> 4]);
    UART_PutChar((unsigned char)HEX_CHARS[v & 0x0F]);
}

void UART_PutUInt(unsigned int v)
{
    char buf[5];
    unsigned char i = 0;

    if (v == 0) {
        UART_PutChar('0');
        return;
    }
    while (v) {
        buf[i++] = (char)('0' + (unsigned char)(v % 10));
        v /= 10;
    }
    while (i) {
        UART_PutChar((unsigned char)buf[--i]);
    }
}

/* ==================== 接收 ==================== */
/* 有数据返回 1 并填 *c, 没数据返回 0 */
unsigned char UART_ReadChar(unsigned char *c)
{
    if (rx_head == rx_tail) {
        return 0;
    }
    *c = rx_buf[rx_tail];
    rx_tail = (unsigned char)((rx_tail + 1) & (RX_BUF_SIZE - 1));
    return 1;
}

/* ==================== 命令处理 ==================== */
/* 不区分大小写的整串比较 */
static unsigned char cmd_eq(const char *line, const char *cmd)
{
    unsigned char i = 0;
    unsigned char a;
    unsigned char b;

    while (line[i] && cmd[i]) {
        a = (unsigned char)line[i];
        b = (unsigned char)cmd[i];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
        if (a != b) return 0;
        i++;
    }
    return (unsigned char)((unsigned char)line[i] == (unsigned char)cmd[i]);
}

static void handle_line(char *line)
{
    unsigned int i;

    if (cmd_eq(line, "help") || cmd_eq(line, "?")) {
        UART_PutString("[cmd]\r\n");
        UART_PutString("  help/?   show this\r\n");
        UART_PutString("  info     show fosc/baud/regs\r\n");
        UART_PutString("  ping     reply pong\r\n");
        UART_PutString("  hex      send 0x00~0xFF\r\n");
        UART_PutString("  rst      reset LED counter\r\n");
    } else if (cmd_eq(line, "info")) {
        UART_PutString("Fosc = 11.0592MHz\r\n");
        UART_PutString("Baud = ");
        UART_PutUInt(BAUD);
        UART_PutString(" 8-N-1 (SMOD=0)\r\n");
        UART_PutString("TH1  = 0x");
        UART_PutHexByte(TH1);
        UART_PutString("  SCON = 0x");
        UART_PutHexByte(SCON);
        UART_PutString("  PCON = 0x");
        UART_PutHexByte(PCON);
        UART_PutString("\r\nRX   = ");
        UART_PutUInt(rx_total);
        UART_PutString(" bytes\r\n");
    } else if (cmd_eq(line, "rst")) {
        rx_total = 0;
        P2 = 0xFF;                   /* LED 全灭 */
        UART_PutString("counter reset\r\n");
    } else if (cmd_eq(line, "ping")) {
        UART_PutString("pong\r\n");
    } else if (cmd_eq(line, "hex")) {
        for (i = 0; i < 256u; i++) {
            UART_PutHexByte((unsigned char)i);
            UART_PutChar(' ');
            if ((i & 0x0Fu) == 0x0Fu) {
                UART_PutString("\r\n");
            }
        }
    } else {
        UART_PutString("unknown command: ");
        UART_PutString(line);
        UART_PutString("\r\n");
    }
}

/* ==================== 主函数 ==================== */
void main(void)
{
    unsigned char c;
    unsigned char len = 0;
    unsigned char skip_lf = 0;    /* 上一个是 '\r' 时, 丢掉紧跟的 '\n' */

    UART_Init();
    P2 = 0xFF;                       /* LED 全灭(低电平才亮) */

    UART_PutString("\r\n");
    UART_PutString("==============================\r\n");
    UART_PutString(" Puzhong 51 UART test\r\n");
    UART_PutString(" STC89C52RC @ 11.0592MHz\r\n");
    UART_PutString(" Baud = ");
    UART_PutUInt(BAUD);
    UART_PutString(" 8-N-1\r\n");
    UART_PutString(" Type 'help' + Enter\r\n");
    UART_PutString("==============================\r\n");

    while (1) {
        if (!UART_ReadChar(&c)) {
            continue;                /* 没有新数据就继续轮询 */
        }

        /* 串口助手默认发 CRLF: "\r\n" 当作一个换行, 后面的 '\n' 不回显也不计数,
         * 否则 "rst\r\n" 会在复位计数后又收到一个 '\n', LED 又亮成 1 了 */
        if (skip_lf) {
            skip_lf = 0;
            if (c == '\n') {
                continue;
            }
        }

        UART_PutChar(c);             /* 回显 */

#if LED_METER
        rx_total++;
        P2 = (unsigned char)(~rx_total);   /* 8 个 LED 显示收到的字节数 */
#endif

        if (c == '\r' || c == '\n') {
            skip_lf = (unsigned char)(c == '\r');
            if (len > 0) {
                rx_line[len] = '\0';
                UART_PutString("\r\n");
                handle_line(rx_line);
                len = 0;
            }
        } else if (c == 0x08 || c == 0x7F) {   /* 退格 */
            if (len > 0) {
                len--;
                UART_PutString("\b \b");
            }
        } else if (len < LINE_MAX - 1) {
            rx_line[len++] = (char)c;
        }
    }
}
