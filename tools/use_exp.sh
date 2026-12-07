#!/bin/sh
# 在实验之间切换: 把 experiments/<名字>.c 拷成当前编译的 src/main.c
# 用法:
#   tools/use_exp.sh            # 列出所有实验
#   tools/use_exp.sh 05         # 切换到 05 号实验
#   tools/use_exp.sh key        # 切换到文件名里含 "key" 的实验
set -e
cd "$(dirname "$0")/.." || exit 1

list() {
    echo "可用实验:"
    for f in experiments/[0-9]*.c; do
        name=$(basename "$f" .c)
        title=$(sed -n '2p' "$f" | sed 's/^ \* 实验 [0-9]*: //; s/[[:space:]]*$//')
        printf "  %-24s %s\n" "$name" "$title"
    done
}

if [ $# -eq 0 ]; then
    list
    exit 0
fi

arg=$1
target=""
for f in experiments/[0-9]*.c; do
    case "$(basename "$f")" in
        ${arg}*) target="$f"; break ;;
    esac
done
if [ -z "$target" ]; then
    for f in experiments/[0-9]*.c; do
        case "$(basename "$f")" in
            *${arg}*) target="$f"; break ;;
        esac
    done
fi

if [ -z "$target" ]; then
    echo "没找到包含 '$arg' 的实验"
    echo
    list
    exit 1
fi

echo "将用 $(basename "$target") 覆盖 src/main.c"
printf "当前 src/main.c 会先备份到 experiments/_prev_main.c, 继续? [y/N] "
read -r ans
case "$ans" in
    y|Y) ;;
    *) echo "已取消"; exit 1 ;;
esac

cp src/main.c experiments/_prev_main.c
cp "$target" src/main.c
echo "已切换到 $(basename "$target")"
echo "重新编译烧录:  ~/.platformio/penv/bin/pio run -t upload"
