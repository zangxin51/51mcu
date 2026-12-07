# 51mcu —— 普中 51 开发板实验工程

STC89C52RC @ 11.0592MHz，用 PlatformIO + SDCC 编译，stcgal 烧录，
CLion 里开发。原来在 `Documents/PlatformIO/Projects/frist51` 的工程已经合并到这里。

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
| `time0.c` | 定时器 0（1ms），中断函数写在 main 里 | — |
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

> 注意：LED、数码管位选、LCD 控制线都在 P2 上，**同一时刻只能用一个模块**
> （比如接了 LCD 就别再用整口写 P2 的 LED 计数）。

## 相关文档

- [串口通信笔记](docs/uart_notes.md)
- [网页串口助手使用说明](tools/README.md)
- [实验列表](experiments/README.md)
