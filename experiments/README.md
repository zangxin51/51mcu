# 小实验合集

这些是跟着视频敲的每个实验的 `main()`。**它们不参与编译**——PlatformIO 只编译
`src/`，所以 30 个 `main()` 放在一起也不会冲突，`src/` 永远是"能直接编译"的状态。

## 怎么切换

```bash
tools/use_exp.sh           # 列出所有实验
tools/use_exp.sh 05        # 切到 05 号（会把当前 src/main.c 备份成 _prev_main.c）
tools/use_exp.sh key       # 按名字片段匹配
```

也可以手动：

```bash
cp experiments/08_nixie_one.c src/main.c
~/.platformio/penv/bin/pio run -t upload
```

> 比 `xxx.c.bak` 好在哪：
> `.bak` 放在 `src/` 里虽然不会被编译，但看不出实验顺序，也容易误改；
> 放到 `experiments/` 之后，`src/` 只保留**当前要烧的那一个程序**，
> 切回去只要一条命令，而且每个文件都标了编号。

## 实验列表

| # | 文件 | 实验 | 关键点 |
| --- | --- | --- | --- |
| 01 | `01_led_on.c` | 点亮一个 LED | 低电平点亮、`P2 = 0xFE` |
| 02 | `02_led_blink.c` | LED 闪烁 | 软件延时、`delay.h` |
| 03 | `03_led_chase.c` | 流水灯 | 查表法、`__code` 存 Flash |
| 04 | `04_key_led_switch.c` | 按住亮松开灭 | 按键消抖的正确位置 |
| 05 | `05_key_led_toggle.c` | 按一下翻转 | 为什么用 `^= 1` 而不是 `~` |
| 06 | `06_key_move_led.c` | 亮点左右移动 | 无符号数边界判断 |
| 07 | `07_key_binary_count.c` | 按键二进制计数 | 计数器思路（后来用到串口上） |
| 08 | `08_nixie_one.c` | 一位数码管 | 段码表、74HC138 位选 |
| 09 | `09_nixie_scan.c` | 动态扫描 | 2ms 轮询、消影 |
| 10 | `10_nixie_driver.c` | 抽成驱动 | 头文件只放声明 |
| 11 | `11_matrix_key.c` | 矩阵键盘 + LCD | 行/列扫描 |
| 12 | `12_matrix_key_lock.c` | 矩阵键盘密码锁 | 累加密码、状态机 |
| 13 | `13_lcd_test.c` | LCD1602 函数测试 | 6 个显示函数 |
| 14 | `14_lcd_count.c` | LCD 数字自增 | `Length` 别超过 5 |
| 15 | `15_timer_blink.c` | 定时器 1s 闪灯 | 16 位定时器、重装初值 |
| 16 | `16_timer_key_chase.c` | 定时器 + 按键控制方向 | `volatile`、`crol/cror` |
| 17 | `17_timer_lcd_clock.c` | 定时器 + LCD 时钟 | 中断计数、主循环刷屏 |
| 18 | `18_uart_echo.c` | 串口回显 | 查询方式、RI/TI |
| 18 | `18_uart_interrupt_version.c` | 串口回显（中断 + 环形缓冲） | 中断收发、LCD 显示收到的字节数 |
| 19 | `19_LED_MATRIX_01.c` | 8×8 点阵屏：595 行驱动 + P0 列扫描 | 逐列扫描、换列消影 |
| 19 | `19_led_matrix_02.c` | 点阵屏抽成 `MatrixLED` 驱动 | 和 01 同一张图 |
| 19 | `19_led_matrix_03.c` | 点阵屏滚动显示文字 | 字模 + 索引、滑动窗口 |
| 20 | `20_ds1302_01.c` | DS1302 实时时钟 + LCD1602 显示 | BCD 转换、15 时钟读时序 |
| 20 | `20_ds1302_02.c` | DS1302 可调时钟（按键设置时间） | K1~K4 设置、退出时写回芯片 |
| 21 | `21_buzzer_01.c` | 蜂鸣器：按键响一声 + 数码管显示键值 | 软件 `Delay500us` 翻转，约 1kHz |
| 21 | `21_buzzer_02.c` | 蜂鸣器播放《小星星》 | Timer0 中断翻转、音高查表（1=C） |
| 21 | `21_buzzer_03.c` | 蜂鸣器播放《天空之城》 | Timer0 重装值、简谱数组（1=D） |
| 22 | `22_pwm_01.c` | PWM 呼吸灯（软件延时） | 低电平点亮、用亮灭时长模拟占空比 |
| 22 | `22_pwm_02.c` | PWM 按键调速（Timer0 方式1） | `%=` 被编成 `__modsint`，中断太长会丢节拍 |
| 22 | `22_pwm_03.c` | PWM 按键调速（Timer0 方式2 自动重装） | `0xA4` 数 92 拍，实测约 100Hz |

## 合并时做的统一和修正

1. **统一用 `src/` 里的驱动**：原实验各自复制了一份 `Delay1ms` / `Nixie` / `SEG_CODE`，
   合并后会和工作区里的 `delay.c`、`nixie.c` 造成重复定义，所以改成 `#include` 驱动头文件。
   实验 08/09 保留了内联版本（教学用），函数加了 `static`，不会和驱动冲突。
2. **`nixie.h` 拆开**：原来头文件里带着函数体，任何文件一 `#include` 就会重复定义。
3. **修正的小 bug**：
   - `04` 补上 `#include "delay.h"`，消抖放对位置；
   - `06` 的下标边界（无符号数不能 `< 0`）；
   - `14` 的 `LCD_ShowNum(..., 10)` 改成 3 位（函数最多支持 5 位）；
   - `15/16/17` 的 `TMOD` 用 `=` 而不是 `^=`；
   - 中断与主循环共享的变量加 `volatile`。
