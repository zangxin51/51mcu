# 普中 HC6800-ES V2.0 烧录修复脚本
#
# 背景：普中板的单片机电源受 CH340 的 DTR 信号线控制（自动下载电路），
# PlatformIO 默认给 stcgal 加的 "-a"（自动复位）时序与板子不兼容，
# 会导致电源被拉死、卡在 "Waiting for MCU"。
#
# 本脚本去掉 "-a"，改为手动冷启动流程：
#   看到 "Waiting for MCU, please cycle power" 后，
#   手动「关电源开关 → 开电源开关」即可（与 STC-ISP 官方流程一致）。
Import("env")

flags = list(env.get("UPLOADERFLAGS", []))
if "-a" in flags:
    flags.remove("-a")
env.Replace(UPLOADERFLAGS=flags)
