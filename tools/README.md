# 普中 51A2 串口测试指南（macOS）

macOS 上没有 STC-ISP，所以这里用 **stcgal** 烧录，用自带的 **网页串口助手**
收发数据；STC-ISP 里那个「串口助手 + 波特率计算器」的功能这里都有。

| 文件 | 作用 |
| --- | --- |
| `src/main.c` | **最简版**串口程序（60 行：查询方式收发 + 回显 + LED 计数） |
| `docs/uart_advanced_main.c` | 进阶版（中断 + 环形缓冲 + `help`/`ping` 命令），不参与编译 |
| `docs/uart_notes.md` | 讲清楚串口用的 4 个寄存器和 2 个标志 |
| `tools/serial_assistant.py` | 网页版串口助手（收发、HEX、时间戳、定时发送、波特率计算器） |

![串口助手界面](screenshot.png)

---

## 一、烧录程序

```bash
cd ~/CLionProjects/51mcu

# 1) 编译（顺便检查有没有语法/链接错误）
~/.platformio/penv/bin/pio run

# 2) 烧录
~/.platformio/penv/bin/pio run -t upload
```

看到 `Waiting for MCU, please cycle power` 时，**把板子上的电源开关关一下再打开**
（普中板的自动复位电路和 stcgal 的 `-a` 不兼容，所以项目里用 `no_autoreset.py`
去掉了自动复位，只能手动断电一次）。

也可以不用 PlatformIO，直接调 stcgal：

```bash
~/.pyenv/shims/stcgal -P stc89 -p /dev/cu.usbserial-110 \
  .pio/build/STC89C52RC/firmware.hex
```

> 串口设备名以 `~/.platformio/penv/bin/pio device list` 或
> `python3 tools/serial_assistant.py --list` 的输出为准，可能是
> `/dev/cu.usbserial-110` 或 `/dev/cu.usbserial-10`。

---

## 二、打开串口助手

```bash
python3 tools/serial_assistant.py
```

会自动打开浏览器（默认 <http://127.0.0.1:8899/>），然后：

1. 串口下拉框选 `/dev/cu.usbserial-110`
2. 波特率填 `9600`（和 `main.c` 里的 `BAUD` 一致）
3. 点「打开串口」——打开的一瞬间板子会被 DTR 断电重启，接收区能看到开机横幅：

```
==============================
 Puzhong 51 UART test
 STC89C52RC @ 11.0592MHz
 Baud = 9600 8-N-1
 Type 'help' + Enter
==============================
```

4. 在下面输入框打 `help`，按 Enter（或点「发送」）

常用参数：

```bash
python3 tools/serial_assistant.py --list                 # 只列串口
python3 tools/serial_assistant.py --port /dev/cu.usbserial-110 --baud 9600
python3 tools/serial_assistant.py --http-port 9000 --no-browser
python3 tools/serial_assistant.py --calc 9600            # 命令行算波特率
```

---

## 三、main.c 做了什么

### 当前版本（最简版，60 行）

- 上电发一行 `Hello 51!` + 使用提示
- **你发什么它就回什么**（原样回显），说明收、发两个方向都通了
- P2 的 8 个 LED 用二进制显示“已收到多少字节”

没有中断、没有缓冲区、没有命令解析——对应 `docs/uart_notes.md` 的第一节。

### 进阶版（`docs/uart_advanced_main.c`）

想用下面这些命令，把进阶版拷回 `src/main.c` 重新烧录即可：

```bash
cp docs/uart_advanced_main.c src/main.c
```

| 命令 | 说明 |
| --- | --- |
| `help` 或 `?` | 命令列表 |
| `info` | 打印晶振、波特率、TH1/SCON/PCON |
| `ping` | 回复 `pong` |
| `hex` | 发送 `0x00`~`0xFF`，用来测「HEX 显示」 |
| `rst` | 清零 LED 计数 |

### 板子上的 LED 指示

`main.c` 里 `LED_METER = 1` 时，**P2 的 8 个 LED 用二进制显示“已收到的字节数”**。
原理图是 `VCC → LED → RP9/RP10(471Ω) → P2.0~P2.7`，所以**低电平点亮**，
并且 **D1 = P2.0（最低位）… D8 = P2.7（最高位）**，代码里是 `P2 = ~计数`：

| 发送 | 收到的字节数 | 二进制 | 亮的 LED |
| --- | --- | --- | --- |
| `help` + 回车（CRLF） | 5 | `0000 0101` | **D1、D3** |
| 再发 `ping` + 回车 | 10 | `0000 1010` | **D2、D4** |
| `rst` + 回车 | 0 | `0000 0000` | **全灭** |

- 行尾 CRLF 的 `\r\n` 只算**一个**字节（`main.c` 里会把紧跟 `\r` 的 `\n` 丢掉），
  所以 `rst` 之后不会再被 `\n` 把计数顶成 1
- 收满 256 字节后归零，也可以发 `rst` 手动清零
- `info` 里也会打印 `RX = N bytes`

![LED 模块原理图](led_module.png)

> 这一版没有驱动 LCD1602（要调用 `LCD_Init()` / `LCD_ShowString()` 才会显示）。
> 而且 LCD 的 RS/RW/EN 接在 P2.5~P2.7，和 LED 计数抢 P2，两者只能选一个：
> 插了 LCD 就把 `main.c` 里的 `LED_METER` 改成 0。

随便打点字再回车，会看到 `unknown command: xxx`——说明收、发两个方向都通了。

---

## 四、硬件上要注意的

1. **P5 跳线帽**：用黄色跳线帽把 P5 端子的 **1-2、3-4 短接**，
   CH340 才和单片机的 P3.0/P3.1 连上（不插就是只烧录不进串口）。
2. **别按 K1/K2**：板上独立按键也接在 P3.1/P3.0，按住会干扰串口。
3. **供电**：普中板 CH340 的 DTR 参与供电控制，脚本打开串口后默认把 DTR/RTS
   拉低（界面上两个勾都不打）。如果打开串口后板子电源灯灭了，把 `DTR` 打勾、
   点「应用」即可。
4. **晶振**：板载 11.0592MHz，9600bps 误差 0%；如果换成 12MHz 晶振，9600 会有
   约 8.5% 误差，基本一定乱码。

---

## 五、波特率怎么算

串口方式 1（8 位 UART），用定时器 1 方式 2 产生波特率：

```
baud = (2^SMOD / 32) * (Fosc / 12) / (256 - TH1)
```

- `SMOD = 0`：`TH1 = 256 - Fosc / (384 * baud)`
- 11.0592MHz + SMOD=0：1200→`0xE8`，2400→`0xF4`，4800→`0xFA`，9600→`0xFD`
- 19200 要 `SMOD=1` + `0xFD`（`main.c` 里写死了 SMOD=0，改波特率要一起改）

网页右侧的「波特率计算器」会同时给出 **定时器1(SMOD=0 / SMOD=1)** 和
**定时器2 自动重装 (RCAP2)** 三种方案的重装值和实际误差，也能一键复制初始化代码。

命令行版：

```bash
python3 tools/serial_assistant.py --calc 9600
python3 tools/serial_assistant.py --calc 19200 --fosc 12
```

---

## 六、常见问题

| 现象 | 原因 |
| --- | --- |
| 打开串口提示「端口被占用」 | 先关掉 `screen`、`pio device monitor`、STC-ISP、Arduino 串口监视器等 |
| 收到一堆乱码 | 波特率不一致；或晶振不是 11.0592MHz；或 `main.c` 里 `BAUD` 和助手不一致 |
| 一个字节都收不到 | P5 跳线帽没短接 / 程序没烧进去（重新按一下复位键） |
| 板子打开串口后不亮 | DTR 极性反了：勾上 DTR 点「应用」 |
| 烧录卡在 `Waiting for MCU` | 记得手动关→开电源开关；或 USB 线只供电不传数据 |
