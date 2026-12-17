# 51mcu —— 普中 51 开发板实验工程

[![Build](https://github.com/zangxin51/51mcu/actions/workflows/build.yml/badge.svg)](https://github.com/zangxin51/51mcu/actions/workflows/build.yml)

STC89C52RC @ 11.0592MHz，用 PlatformIO + SDCC 编译，stcgal 烧录，
CLion 里开发。原来是跟着 B 站「江协科技」的视频一个实验一个工程写，
后来合并成了一个工程：**一份驱动 + 30 个实验 + 一个网页串口助手**。

![串口助手](tools/screenshot.png)

用浏览器就能收发串口数据、算波特率，代替 Windows 上的 STC-ISP 串口助手：

```bash
python3 tools/serial_assistant.py
```

## 目录

```
src/          当前要烧录的程序：main.c + 各个驱动（一次只编一个 main）
experiments/  所有小实验的 main()，不参与编译，用 tools/use_exp.sh 切换
docs/         串口笔记、进阶版串口程序（中断 + 缓冲区）
tools/        网页串口助手、实验切换脚本
test/         PlatformIO 自带的测试目录（暂时空着）
```

## 编译 / 烧录

```bash
~/.platformio/penv/bin/pio run              # 编译
~/.platformio/penv/bin/pio run -t upload    # 烧录
```

看到 `Waiting for MCU, please cycle power` 时，把板子电源开关关一下再打开
（普中板的自动复位电路和 stcgal 的 `-a` 不兼容，项目里用 `no_autoreset.py` 去掉了自动复位）。

## 在 Windows 上使用

Windows 上流程完全一样，PlatformIO 会自己装好 SDCC：

1. 装 Python 3，然后 `pip install platformio`（或直接用 VSCode 的 PlatformIO 插件）
2. 装 CH340 驱动（板子上的 USB 转串口芯片，Win10/11 一般插上自动装好）
3. 插上板子，`pio device list` 看端口名，一般是 `COM3`
4. 烧录：`pio run -t upload`；有多个串口时加 `--upload-port COM3`，
   或者把 `platformio.ini` 里 `upload_port = COM3` 那行的注释打开
5. 同样在看到 `Waiting for MCU, please cycle power` 时按一下电源开关

串口助手是纯 Python 的，Windows 上也能用：

```bat
python tools\serial_assistant.py --port COM3
```

> `sdcc-mcs51.yaml` 是给 CLion 代码提示用的（不影响编译），里面的 include 路径
> 换成 Windows 的 `C:/Users/你的用户名/.platformio/packages/toolchain-sdcc/share/sdcc/include` 即可。

## 切换实验

```bash
tools/use_exp.sh 05        # 把 05 号实验拷成 src/main.c
tools/use_exp.sh           # 列出全部
```

## 驱动一览

| 驱动 | 作用 | 用到的引脚 |
| --- | --- | --- |
| `delay.c` | `Delay1ms` 软件延时 | — |
| `key.c` | 4 个独立按键 `getKey()` 1~4 | K1=P3.1 K2=P3.0 K3=P3.2 K4=P3.3 |
| `MatrixKey.c` | 4×4 矩阵键盘 `matrixKey()` 1~16 | P1 |
| `nixie.c` | 动态数码管 `Nixie(1~8, 0~9)` | 段选 P0，位选 P2.2/P2.3/P2.4 → 74HC138 |
| `LCD1602.c` | 1602 液晶 | 数据 P0，RS=P2.6 RW=P2.5 EN=P2.7 |
| `MatrixLED.c` | 8×8 点阵（595 行驱动 + P0 列扫描） | SER=P3.4 RCLK=P3.5 SRCLK=P3.6，列 P0 |
| `DS1302.c` | DS1302 实时时钟读写 | I/O=P3.4 CE=P3.5 SCLK=P3.6 |
| `time0.c` | 定时器 0（1ms），中断函数写在 main 里 | — |
| `UART.c` | 串口中断收发（环形缓冲） | RXD=P3.0 TXD=P3.1 |
| `buzzer.c` | `buzzer_Time(ms)`：约 1kHz 响 ms 毫秒（软件翻转） | 蜂鸣器 P2.5 |
| `utils.c` | `crol` / `cror` 循环移位 | — |

## 板子引脚速查（普中）

| 外设 | 引脚 | 备注 |
| --- | --- | --- |
| 8 个 LED (D1~D8) | P2.0~P2.7 | 470Ω 限流，**低电平点亮** |
| 数码管位选 | P2.2/P2.3/P2.4 | 74HC138 的 A/B/C |
| LCD1602 | P0 + P2.5/P2.6/P2.7 | RW/RS/EN |
| 4×4 矩阵键盘 | P1 | |
| 独立按键 | P3.0~P3.3 | K1/K2 与串口共用 |
| 串口 | P3.0 RXD / P3.1 TXD | CH340 经 P5 跳线帽接入 |
| 外部中断 | P3.2 INT0 / P3.3 INT1 | 也是 K3/K4 |
| 蜂鸣器 | P2.5（BEEP/BZ 跳线后） | 普中-2/3/4 图与 P2.5 相关；HC6800-ES 手册/江协 A2 是 P1.5，以板上丝印和跳线为准 |

> 注意：LED、数码管位选、LCD 控制线都在 P2 上，**同一时刻只能用一个模块**
> （比如接了 LCD 就别再用整口写 P2 的 LED 计数）。

## 相关文档

- [串口通信笔记](docs/uart_notes.md)
- [网页串口助手使用说明](tools/README.md)
- [实验列表](experiments/README.md)
