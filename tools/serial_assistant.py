#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""普中 51 开发板串口助手（macOS 上用，替代 STC-ISP 的串口助手）

功能:
  * 网页界面: 选串口、改波特率、收发数据、HEX 显示/发送、时间戳、定时发送
  * 波特率计算器: 根据晶振算 TH1 / RCAP2 和实际误差，并生成 C 初始化代码
  * 默认打开串口时把 DTR/RTS 拉低（普中板 DTR 控制供电，不拉低会掉电）

用法:
  python3 tools/serial_assistant.py                    # 启动网页串口助手
  python3 tools/serial_assistant.py --port /dev/cu.usbserial-110 --baud 9600
  python3 tools/serial_assistant.py --list             # 列出串口
  python3 tools/serial_assistant.py --calc 9600        # 命令行算波特率

依赖: pyserial（已安装 3.5）
"""

import argparse
import base64
import json
import math
import os
import re
import socket
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover
    sys.stderr.write("缺少 pyserial: python3 -m pip install pyserial\n")
    sys.exit(1)


COMMON_BAUDS = [1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200]


# --------------------------------------------------------------------------
# 串口状态 + 事件队列（SSE 推送给网页）
# --------------------------------------------------------------------------
class Hub:
    def __init__(self):
        self.cond = threading.Condition(threading.RLock())
        self.events = []
        self.next_seq = 1
        self.ser = None
        self.port = None
        self.baud = None
        self.rx_bytes = 0
        self.tx_bytes = 0
        self._closing = False

    # ---- 事件 ----
    def push(self, etype, **kw):
        with self.cond:
            ev = {"seq": self.next_seq, "ts": round(time.time() * 1000), "type": etype}
            ev.update(kw)
            self.next_seq += 1
            self.events.append(ev)
            if len(self.events) > 5000:
                del self.events[:1000]
            self.cond.notify_all()

    def current_seq(self):
        with self.cond:
            return self.next_seq - 1

    def wait_event(self, last_seq, timeout):
        with self.cond:
            end = time.time() + timeout
            while True:
                if self.events:
                    first = self.events[0]["seq"]
                    if last_seq < first - 1:
                        return self.events[0]
                    idx = last_seq - first + 1
                    if 0 <= idx < len(self.events):
                        return self.events[idx]
                remain = end - time.time()
                if remain <= 0:
                    return None
                self.cond.wait(remain)

    # ---- 状态 ----
    def status(self):
        with self.cond:
            return {
                "connected": self.ser is not None,
                "port": self.port,
                "baud": self.baud,
                "rx": self.rx_bytes,
                "tx": self.tx_bytes,
            }

    # ---- 打开/关闭 ----
    def open(self, port, baud, bytesize=8, parity="N", stopbits=1, dtr=False, rts=False):
        self.close()
        ser = serial.Serial()
        ser.port = port
        ser.baudrate = int(baud)
        ser.bytesize = int(bytesize)
        ser.parity = parity
        ser.stopbits = float(stopbits)
        ser.timeout = 0.02
        ser.write_timeout = 1.0
        try:
            ser.open()
        except Exception as exc:  # noqa: BLE001
            raise RuntimeError(friendly_error(exc, port)) from exc
        # 普中板 DTR 控制单片机供电, 打开后立刻拉低, 否则板子会掉电
        try:
            ser.dtr = bool(dtr)
            ser.rts = bool(rts)
        except Exception:  # noqa: BLE001
            pass

        with self.cond:
            self.ser = ser
            self.port = port
            self.baud = int(baud)
            self.rx_bytes = 0
            self.tx_bytes = 0
            self._closing = False
        threading.Thread(target=self._read_loop, args=(ser,), daemon=True).start()
        self.push("status", **self.status())

    def close(self):
        with self.cond:
            ser, self.ser = self.ser, None
            self._closing = True
        if ser is not None:
            try:
                ser.close()
            except Exception:  # noqa: BLE001
                pass
            self.push("status", **self.status())

    def _read_loop(self, ser):
        while True:
            with self.cond:
                if self.ser is not ser:
                    return
            try:
                waiting = ser.in_waiting
            except Exception:  # noqa: BLE001
                waiting = 0
            try:
                data = ser.read(waiting if waiting > 0 else 1)
            except Exception as exc:  # noqa: BLE001
                if not self._closing:
                    self.push("error", msg=f"串口读取失败: {exc}")
                    self.close()
                return
            if not data:
                continue
            # 把紧随其后到达的字节合并成一条事件, 高波特率时不会产生海量事件
            try:
                waiting = ser.in_waiting
                if waiting:
                    data += ser.read(waiting)
                elif len(data) < 64:
                    time.sleep(0.003)
                    waiting = ser.in_waiting
                    if waiting:
                        data += ser.read(waiting)
            except Exception:  # noqa: BLE001
                pass
            with self.cond:
                self.rx_bytes += len(data)
                rx = self.rx_bytes
            self.push("rx", data=base64.b64encode(data).decode("ascii"), rx=rx)

    def write(self, data):
        with self.cond:
            ser = self.ser
        if ser is None:
            raise RuntimeError("串口还没打开")
        try:
            ser.write(data)
            ser.flush()
        except Exception as exc:  # noqa: BLE001
            raise RuntimeError(f"发送失败: {exc}") from exc
        with self.cond:
            self.tx_bytes += len(data)
            tx = self.tx_bytes
        self.push("tx", tx=tx, n=len(data))

    def set_lines(self, dtr=None, rts=None):
        with self.cond:
            ser = self.ser
        if ser is None:
            raise RuntimeError("串口还没打开")
        if dtr is not None:
            ser.dtr = bool(dtr)
        if rts is not None:
            ser.rts = bool(rts)


HUB = Hub()


def friendly_error(exc, port):
    msg = str(exc)
    low = msg.lower()
    if "permission" in low or "errno 16" in low or "busy" in low:
        return f"打开 {port} 失败: 端口被占用（先关掉 STC-ISP / screen / pio device monitor）"
    if "no such file" in low or "errno 2" in low:
        return f"打开 {port} 失败: 设备不存在（检查 USB 线是否插好）"
    return f"打开 {port} 失败: {msg}"


def list_ports_info():
    result = []
    for p in sorted(list_ports.comports(), key=lambda x: x.device):
        dev = p.device
        # macOS 下 tty.* 和 cu.* 是同一个口, 优先用 cu.*
        if dev.startswith("/dev/tty.") and os.path.exists(dev.replace("/dev/tty.", "/dev/cu.")):
            continue
        result.append({
            "device": dev,
            "description": p.description or "",
            "hwid": p.hwid or "",
        })
    return result


# --------------------------------------------------------------------------
# HTTP 服务
# --------------------------------------------------------------------------
class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    server_version = "PuzhongSerialAssistant/1.0"

    def log_message(self, fmt, *args):  # 静默访问日志
        pass

    # ---- 工具 ----
    def _json(self, obj, code=200):
        body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _html(self, text):
        body = text.encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    # ---- GET ----
    def do_GET(self):
        path = urlparse(self.path).path
        if path in ("/", "/index.html"):
            self._html(PAGE)
        elif path == "/api/ports":
            self._json({"ports": list_ports_info()})
        elif path == "/api/status":
            self._json(HUB.status())
        elif path == "/api/events":
            self._events()
        else:
            self._json({"ok": False, "error": "not found"}, 404)

    def _events(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream; charset=utf-8")
        self.send_header("Cache-Control", "no-cache, no-transform")
        self.send_header("Connection", "close")
        self.end_headers()
        last = HUB.current_seq()
        try:
            while True:
                ev = HUB.wait_event(last, timeout=10.0)
                if ev is None:
                    self.wfile.write(b": ping\n\n")
                    self.wfile.flush()
                    continue
                last = ev["seq"]
                self.wfile.write(("data: " + json.dumps(ev, ensure_ascii=False) + "\n\n").encode("utf-8"))
                self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError, OSError):
            return

    # ---- POST ----
    def do_POST(self):
        path = urlparse(self.path).path
        try:
            length = int(self.headers.get("Content-Length") or 0)
            raw = self.rfile.read(length) if length else b""
            req = json.loads(raw.decode("utf-8") or "{}")
        except Exception:  # noqa: BLE001
            self._json({"ok": False, "error": "请求格式错误"}, 400)
            return

        try:
            if path == "/api/open":
                HUB.open(
                    req["port"],
                    req["baud"],
                    req.get("bytesize", 8),
                    req.get("parity", "N"),
                    req.get("stopbits", 1),
                    req.get("dtr", False),
                    req.get("rts", False),
                )
                self._json({"ok": True, **HUB.status()})
            elif path == "/api/close":
                HUB.close()
                self._json({"ok": True, **HUB.status()})
            elif path == "/api/send":
                data = encode_payload(req)
                HUB.write(data)
                self._json({"ok": True, "n": len(data)})
            elif path == "/api/lines":
                HUB.set_lines(req.get("dtr"), req.get("rts"))
                self._json({"ok": True})
            elif path == "/api/reset-stats":
                with HUB.cond:
                    HUB.rx_bytes = 0
                    HUB.tx_bytes = 0
                self._json({"ok": True, **HUB.status()})
            else:
                self._json({"ok": False, "error": "not found"}, 404)
        except Exception as exc:  # noqa: BLE001
            self._json({"ok": False, "error": str(exc)}, 500)


def encode_payload(req):
    text = req.get("text", "")
    if req.get("hex"):
        cleaned = re.sub(r"0[xX]", " ", text)
        cleaned = re.sub(r"[^0-9a-fA-F]", "", cleaned)
        if len(cleaned) % 2:
            raise ValueError("HEX 数据长度必须是偶数（一个字节两个十六进制字符）")
        data = bytes.fromhex(cleaned)
    else:
        data = text.encode("utf-8")
    eol = {"cr": b"\r", "lf": b"\n", "crlf": b"\r\n", "none": b""}.get(
        str(req.get("eol", "none")).lower(), b""
    )
    return data + eol


# --------------------------------------------------------------------------
# 命令行: 列串口 / 算波特率
# --------------------------------------------------------------------------
def cmd_list():
    ports = list_ports_info()
    if not ports:
        print("没有检测到串口。检查 USB 线，或运行:")
        print("  ls /dev/cu.*")
        return
    print("可用串口:")
    for p in ports:
        print(f"  {p['device']:<28} {p['description']}")


def _pick_best(baud, base, lo, hi, actual_of):
    """把重装值向上/向下取整各试一次, 选实际波特率误差小的那个"""
    best = None
    for cand in (math.floor(base), math.floor(base) + 1):
        if cand < lo or cand > hi:
            continue
        actual = actual_of(cand)
        err = (actual - baud) / baud * 100.0
        if best is None or abs(err) < abs(best[2]):
            best = (cand, actual, err)
    if best is None:
        return None, None, None
    return best


def timer1_values(fosc, baud, smod):
    k = 384.0 / (1 << smod)
    div = fosc / (k * baud)
    return _pick_best(baud, 256 - div, 1, 255,
                      lambda th: fosc / (k * (256 - th)))


def timer2_values(fosc, baud):
    base = 65536 - fosc / (32.0 * baud)
    return _pick_best(baud, base, 0, 65535,
                      lambda rc: fosc / (32.0 * (65536 - rc)))


def cmd_calc(baud, fosc_mhz):
    fosc = fosc_mhz * 1e6
    print(f"晶振 {fosc_mhz:g} MHz, 目标波特率 {baud}\n")
    print(f"{'方式':<22}{'重装值':<12}{'实际波特率':<14}{'误差'}")
    print("-" * 62)
    for smod in (0, 1):
        th, actual, err = timer1_values(fosc, baud, smod)
        name = f"定时器1 方式2 SMOD={smod}"
        if th is None:
            print(f"{name:<22}{'不可用':<12}")
        else:
            print(f"{name:<22}TH1=0x{th:02X}     {actual:<14.3f}{err:+.3f}%")
    rc, actual, err = timer2_values(fosc, baud)
    if rc is None:
        print(f"{'定时器2 自动重装':<22}{'不可用':<12}")
    else:
        print(f"{'定时器2 自动重装':<22}RCAP2=0x{rc:04X}  {actual:<14.3f}{err:+.3f}%")

    print(f"\n常用波特率（晶振 {fosc_mhz:g} MHz，定时器1 SMOD=0）:")
    print(f"{'波特率':<10}{'TH1':<8}{'误差'}")
    for b in COMMON_BAUDS:
        th, _, err = timer1_values(fosc, b, 0)
        if th is None:
            print(f"{b:<10}{'--':<8}")
        else:
            flag = "  <-- 误差大, 会乱码" if abs(err) > 2.0 else ""
            print(f"{b:<10}0x{th:02X}    {err:+.3f}%{flag}")


# --------------------------------------------------------------------------
# 入口
# --------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser(
        description="普中 51 开发板串口助手（网页版）",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    ap.add_argument("--port", help="串口设备, 如 /dev/cu.usbserial-110")
    ap.add_argument("--baud", type=int, default=9600, help="波特率, 默认 9600")
    ap.add_argument("--http-port", type=int, default=8899, help="网页端口, 默认 8899")
    ap.add_argument("--no-browser", action="store_true", help="不自动打开浏览器")
    ap.add_argument("--list", action="store_true", help="列出串口后退出")
    ap.add_argument("--calc", type=int, metavar="BAUD", help="命令行计算波特率后退出")
    ap.add_argument("--fosc", type=float, default=11.0592, help="晶振 MHz, 默认 11.0592")
    args = ap.parse_args()

    if args.list:
        cmd_list()
        return 0
    if args.calc:
        cmd_calc(args.calc, args.fosc)
        return 0

    if args.port and args.port not in ("auto", ""):
        if not os.path.exists(args.port):
            print(f"警告: {args.port} 不存在, 请改用下拉框选择")
        else:
            try:
                HUB.open(args.port, args.baud, dtr=False, rts=False)
                print(f"已打开 {args.port} @ {args.baud}")
            except Exception as exc:  # noqa: BLE001
                print(f"打开失败: {exc}")

    httpd = None
    for offset in range(20):
        port = args.http_port + offset
        try:
            httpd = ThreadingHTTPServer(("127.0.0.1", port), Handler)
            break
        except OSError:
            continue
    if httpd is None:
        print(f"端口 {args.http_port} 起不来, 换一个 --http-port")
        return 1

    url = f"http://127.0.0.1:{httpd.server_address[1]}/"
    print("=" * 52)
    print(" 普中 51 串口助手已启动")
    print(f" 浏览器打开: {url}")
    print(" 关闭: 在这个终端按 Ctrl+C")
    print("=" * 52)
    if not args.no_browser:
        threading.Timer(0.3, lambda: webbrowser.open(url)).start()

    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\n再见")
    finally:
        HUB.close()
        httpd.server_close()
    return 0


# --------------------------------------------------------------------------
# 网页
# --------------------------------------------------------------------------
PAGE = r'''<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<title>普中 51 串口助手</title>
<style>
:root{
  --bg:#0f1115; --panel:#171a21; --panel2:#1b1f27; --line:#2a2f3a;
  --fg:#d7dbe4; --dim:#8b93a3; --accent:#5aa9ff; --ok:#3ddc84; --err:#ff6b6b;
}
*{box-sizing:border-box}
html,body{height:100%}
body{margin:0;display:flex;flex-direction:column;background:var(--bg);color:var(--fg);
  font:13px/1.5 -apple-system,BlinkMacSystemFont,"PingFang SC","Helvetica Neue",Arial,sans-serif}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;
  padding:10px 16px;background:var(--panel);border-bottom:1px solid var(--line)}
h1{margin:0;font-size:15px;font-weight:600}
h1 small{color:var(--dim);font-weight:400;font-size:12px;margin-left:8px}
#conn-state{padding:4px 12px;border-radius:20px;background:#242833;color:var(--dim);font-size:12px}
#conn-state.on{background:rgba(61,220,132,.12);color:var(--ok)}
main{flex:1;display:flex;min-height:0}
aside{width:330px;flex:0 0 330px;border-right:1px solid var(--line);overflow:auto;
  padding:12px;display:flex;flex-direction:column;gap:12px;background:#12151b}
.card{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:11px}
.card h2{margin:0 0 9px;font-size:11px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim)}
.row{display:flex;gap:6px;align-items:center;margin-bottom:7px}
.row:last-child{margin-bottom:0}
label{color:var(--dim);font-size:12px;display:flex;align-items:center;gap:5px}
input,select,textarea,button{font:inherit;color:var(--fg);background:var(--panel2);
  border:1px solid var(--line);border-radius:6px;padding:5px 7px;outline:none}
input[type=checkbox]{accent-color:var(--accent);padding:0}
input:focus,select:focus,textarea:focus{border-color:var(--accent)}
button{cursor:pointer;background:#232834;color:var(--fg)}
button:hover{background:#2b3140}
button.primary{background:var(--accent);border-color:var(--accent);color:#06101d;font-weight:600}
button.primary:hover{background:#78b9ff}
button.danger{background:#3a1f25;border-color:#5a2b33;color:#ff9a9a}
select#port{flex:1;min-width:0}
input.num{width:72px}
.hint{color:#6f7787;font-size:11px;line-height:1.45;margin-top:6px}
.term{flex:1;display:flex;flex-direction:column;gap:8px;padding:12px;min-width:0}
.toolbar{display:flex;flex-wrap:wrap;align-items:center;gap:10px;font-size:12px;color:var(--dim)}
.toolbar .sp{flex:1}
#rx{flex:1;margin:0;overflow:auto;background:#0a0c10;border:1px solid var(--line);
  border-radius:8px;padding:10px 12px;white-space:pre-wrap;word-break:break-all;
  font:12.5px/1.55 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;color:#b8f5c6}
#rx .err{color:var(--err)}
#tx{height:72px;resize:vertical;font:12.5px/1.5 ui-monospace,SFMono-Regular,Menlo,monospace}
table{width:100%;border-collapse:collapse;font-size:11.5px}
th,td{text-align:left;padding:3px 4px;border-bottom:1px solid #232833}
th{color:var(--dim);font-weight:500}
td.mono,.mono{font-family:ui-monospace,SFMono-Regular,Menlo,monospace}
tr.hl td{background:rgba(90,169,255,.09)}
.bad{color:var(--err)}
.good{color:var(--ok)}
#stat{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:11.5px}
</style>
</head>
<body>
<header>
  <h1>普中 51 串口助手 <small>替代 STC-ISP 的串口助手 · STC89C52RC</small></h1>
  <div id="conn-state">未连接</div>
</header>

<main>
  <aside>
    <section class="card">
      <h2>串口连接</h2>
      <div class="row">
        <select id="port"></select>
        <button id="refresh" title="重新扫描串口">刷新</button>
      </div>
      <div class="row">
        <label>波特率</label>
        <input id="baud" class="num" list="baud-list" value="9600">
        <datalist id="baud-list">
          <option value="1200"><option value="2400"><option value="4800">
          <option value="9600"><option value="19200"><option value="38400">
          <option value="57600"><option value="115200">
        </datalist>
      </div>
      <div class="row">
        <label>数据位 <select id="databits"><option>8</option><option>7</option><option>6</option><option>5</option></select></label>
        <label>校验 <select id="parity">
          <option value="N">无</option><option value="E">偶</option><option value="O">奇</option>
        </select></label>
        <label>停止位 <select id="stopbits"><option>1</option><option>1.5</option><option>2</option></select></label>
      </div>
      <div class="row">
        <button id="toggle" class="primary">打开串口</button>
        <span id="stat">RX 0 B　TX 0 B</span>
      </div>
      <div class="row">
        <label><input type="checkbox" id="dtr"> DTR</label>
        <label><input type="checkbox" id="rts"> RTS</label>
        <button id="apply-lines">应用</button>
      </div>
      <div class="hint">普中板 DTR 控制供电：打开串口时默认拉低 DTR/RTS（不打勾）。若打开后板子电源灯灭了，把 DTR 打勾再点“应用”。</div>
    </section>

    <section class="card">
      <h2>波特率计算器</h2>
      <div class="row">
        <label>晶振 MHz <input id="fosc" class="num" value="11.0592"></label>
        <label>波特率 <input id="cbaud" class="num" value="9600"></label>
      </div>
      <div class="row">
        <button id="calc" class="primary">计算</button>
        <button id="copy-code">复制初始化代码</button>
      </div>
      <table id="calc-table"></table>
      <div class="hint" id="calc-note"></div>
    </section>
  </aside>

  <section class="term">
    <div class="toolbar">
      <strong style="color:var(--fg)">接收</strong>
      <label><input type="checkbox" id="hexview"> HEX 显示</label>
      <label><input type="checkbox" id="ts"> 时间戳</label>
      <label><input type="checkbox" id="autoscroll" checked> 自动滚动</label>
      <span class="sp"></span>
      <button id="clear">清空</button>
      <button id="save">保存日志</button>
    </div>
    <pre id="rx"></pre>
    <div class="toolbar">
      <strong style="color:var(--fg)">发送</strong>
      <label><input type="checkbox" id="hexsend"> HEX 发送</label>
      <label>行尾
        <select id="eol">
          <option value="none">无</option>
          <option value="crlf" selected>CRLF</option>
          <option value="cr">CR</option>
          <option value="lf">LF</option>
        </select>
      </label>
      <label><input type="checkbox" id="timed"> 定时</label>
      <input id="interval" class="num" value="1000" title="定时发送间隔(ms)"> ms
      <span class="sp"></span>
      <button id="send" class="primary">发送 (Enter)</button>
    </div>
    <textarea id="tx" placeholder="输入要发送的内容，Enter 发送，Shift+Enter 换行；↑/↓ 翻历史"></textarea>
  </section>
</main>

<script>
"use strict";
const $ = (id) => document.getElementById(id);

let connected = false;
let es = null;
let atLineStart = true;
const decoder = new TextDecoder("utf-8");
const COMMON_BAUDS = [1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200];

/* ---------------- 工具 ---------------- */
function tsStr(ms) {
  const d = new Date(ms);
  const p = (n, w = 2) => String(n).padStart(w, "0");
  return p(d.getHours()) + ":" + p(d.getMinutes()) + ":" + p(d.getSeconds()) + "." + p(d.getMilliseconds(), 3);
}
function b64ToBytes(b64) {
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}
async function api(path, body) {
  const opt = body === undefined ? { method: "GET" } :
    { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) };
  const r = await fetch(path, opt);
  return await r.json();
}
function append(s, cls) {
  const pre = $("rx");
  const stick = $("autoscroll").checked;
  if (cls) {
    const sp = document.createElement("span");
    sp.className = cls;
    sp.textContent = s;
    pre.appendChild(sp);
  } else {
    pre.appendChild(document.createTextNode(s));
  }
  if (pre.textContent.length > 300000) pre.textContent = pre.textContent.slice(-200000);
  if (stick) pre.scrollTop = pre.scrollHeight;
}

/* ---------------- 串口列表 / 状态 ---------------- */
async function loadPorts() {
  const j = await api("/api/ports");
  const sel = $("port");
  const cur = sel.value;
  sel.innerHTML = "";
  (j.ports || []).forEach((p) => {
    const o = document.createElement("option");
    o.value = p.device;
    o.textContent = p.device + (p.description && p.description !== "n/a" ? "  ·  " + p.description : "");
    sel.appendChild(o);
  });
  if (!sel.options.length) {
    const o = document.createElement("option");
    o.value = "";
    o.textContent = "(没有检测到串口，点刷新)";
    sel.appendChild(o);
    return;
  }
  if (cur && [...sel.options].some((o) => o.value === cur)) sel.value = cur;
  else {
    const pref = [...sel.options].find((o) => /usbserial|wchusb|SLAB|CH34/i.test(o.value));
    sel.value = pref ? pref.value : sel.options[0].value;
  }
}

function setStatus(s) {
  if (typeof s.connected === "boolean") connected = s.connected;
  const st = $("conn-state");
  if (connected) {
    st.textContent = (s.port || "") + " @ " + (s.baud || "");
    st.classList.add("on");
  } else {
    st.textContent = "未连接";
    st.classList.remove("on");
  }
  $("toggle").textContent = connected ? "关闭串口" : "打开串口";
  $("toggle").className = connected ? "danger" : "primary";
  $("port").disabled = connected;
  $("baud").disabled = connected;
  updateStat(s.rx, s.tx);
}
function updateStat(rx, tx) {
  if (typeof rx !== "number") return;
  $("stat").textContent = "RX " + rx + " B　TX " + (tx || 0) + " B";
}

/* ---------------- 打开 / 关闭 ---------------- */
async function toggle() {
  if (connected) {
    await api("/api/close", {});
    return;
  }
  const port = $("port").value;
  if (!port) { alert("先选一个串口"); return; }
  const j = await api("/api/open", {
    port: port,
    baud: Number($("baud").value) || 9600,
    bytesize: Number($("databits").value),
    parity: $("parity").value,
    stopbits: Number($("stopbits").value),
    dtr: $("dtr").checked,
    rts: $("rts").checked,
  });
  if (!j.ok) alert(j.error || "打开失败");
}

/* ---------------- 收发 ---------------- */
function onRx(ev) {
  const bytes = b64ToBytes(ev.data || "");
  updateStat(ev.rx, undefined);
  if (!bytes.length) return;
  if ($("hexview").checked) {
    const hex = Array.from(bytes).map((b) => b.toString(16).toUpperCase().padStart(2, "0")).join(" ");
    append(($("ts").checked ? "[" + tsStr(ev.ts) + "] " : "") + hex + "\n");
    atLineStart = true;
    return;
  }
  const text = decoder.decode(bytes, { stream: true });
  if (!text) return;
  if ($("ts").checked && atLineStart) append("[" + tsStr(ev.ts) + "] ");
  append(text);
  atLineStart = text.endsWith("\n");
}

async function send() {
  if (!connected) { append("[提示] 先打开串口\n", "err"); return; }
  const text = $("tx").value;
  if (!text) return;
  const j = await api("/api/send", {
    text: text,
    hex: $("hexsend").checked,
    eol: $("eol").value,
  });
  if (!j.ok) append("[发送失败] " + (j.error || "") + "\n", "err");
  else pushHistory(text);
}

/* ---------------- SSE ---------------- */
function connectSSE() {
  es = new EventSource("/api/events");
  es.onmessage = (e) => {
    let ev;
    try { ev = JSON.parse(e.data); } catch (_) { return; }
    if (ev.type === "rx") onRx(ev);
    else if (ev.type === "status") setStatus(ev);
    else if (ev.type === "tx") updateStat(undefined, ev.tx);
    else if (ev.type === "error") append("[错误] " + (ev.msg || "") + "\n", "err");
  };
  es.onerror = () => { /* EventSource 会自动重连 */ };
}

/* ---------------- 发送历史 ---------------- */
const HIST_KEY = "pz51-serial-history";
let hist = [];
let histPos = 0;
try { hist = JSON.parse(localStorage.getItem(HIST_KEY) || "[]"); } catch (_) { hist = []; }
function pushHistory(text) {
  hist = hist.filter((h) => h !== text);
  hist.unshift(text);
  hist = hist.slice(0, 30);
  histPos = 0;
  try { localStorage.setItem(HIST_KEY, JSON.stringify(hist)); } catch (_) {}
}
function histMove(dir) {
  if (!hist.length) return;
  histPos = Math.min(hist.length, Math.max(0, histPos + dir));
  $("tx").value = histPos === 0 ? "" : hist[histPos - 1];
  $("tx").focus();
}

/* ---------------- 波特率计算 ---------------- */
function pickBest(fosc, baud, base, lo, hi, actualOf) {
  let best = null;
  for (const cand of [Math.floor(base), Math.floor(base) + 1]) {
    if (cand < lo || cand > hi) continue;
    const actual = actualOf(cand);
    const err = (actual - baud) / baud * 100;
    if (!best || Math.abs(err) < Math.abs(best.err)) {
      best = { ok: true, val: cand, actual: actual, err: err };
    }
  }
  return best || { ok: false };
}
function t1(fosc, baud, smod) {
  const k = 384 / Math.pow(2, smod);
  return pickBest(fosc, baud, 256 - fosc / (k * baud), 1, 255, function (th) {
    return fosc / (k * (256 - th));
  });
}
function t2(fosc, baud) {
  return pickBest(fosc, baud, 65536 - fosc / (32 * baud), 0, 65535, function (rc) {
    return fosc / (32 * (65536 - rc));
  });
}
function hex2(n) { return n.toString(16).toUpperCase().padStart(2, "0"); }
function cell(r, digits) {
  if (!r.ok) return '<span class="bad">不可用</span>';
  const val = "0x" + (digits === 4 ? r.val.toString(16).toUpperCase().padStart(4, "0") : hex2(r.val));
  const errTxt = (r.err >= 0 ? "+" : "") + r.err.toFixed(2) + "%";
  const cls = Math.abs(r.err) > 2 ? "bad" : "good";
  return '<span class="mono">' + val + '</span> <span class="' + cls + '">' + errTxt + "</span>";
}
function runCalc() {
  const fosc = Number($("fosc").value) * 1e6;
  const baud = Number($("cbaud").value);
  if (!(fosc > 0) || !(baud > 0)) { $("calc-table").innerHTML = ""; return; }

  const b0 = t1(fosc, baud, 0), b1 = t1(fosc, baud, 1), b2 = t2(fosc, baud);
  const rows = [
    ["定时器1 方式2 (SMOD=0)", cell(b0, 2)],
    ["定时器1 方式2 (SMOD=1)", cell(b1, 2)],
    ["定时器2 自动重装", cell(b2, 4)],
  ];
  let html = "<tr><th>方式</th><th>重装值 / 误差</th></tr>";
  rows.forEach((r) => { html += "<tr><td>" + r[0] + "</td><td>" + r[1] + "</td></tr>"; });

  html += '<tr><th colspan="2" style="padding-top:8px">同一晶振下的常用波特率（定时器1 SMOD=0）</th></tr>';
  COMMON_BAUDS.forEach((b) => {
    const r = t1(fosc, b, 0);
    html += '<tr' + (b === baud ? ' class="hl"' : "") + "><td>" + b + "</td><td>" + cell(r, 2) + "</td></tr>";
  });
  $("calc-table").innerHTML = html;

  const best = [b0, b1, b2].filter((r) => r.ok).sort((x, y) => Math.abs(x.err) - Math.abs(y.err))[0];
  $("calc-note").textContent = best
    ? "最佳实际波特率 " + best.actual.toFixed(3) + "，误差 " + best.err.toFixed(3) + "%（|误差|>2% 基本会乱码）"
    : "这组晶振/波特率组合无法精确生成，换 11.0592MHz 晶振或用 STC-ISP 的波特率计算器验证。";
}
function genCode() {
  const fosc = Number($("fosc").value) * 1e6;
  const baud = Number($("cbaud").value);
  const r = t1(fosc, baud, 0);
  if (!r.ok) return "/* 该组合不可用 */";
  const th = hex2(r.val);
  return [
    "/* " + $("fosc").value + "MHz -> " + baud + "bps, 定时器1 方式2 */",
    "SCON = 0x50;                  /* 方式1: 8位UART, 允许接收 */",
    "PCON &= 0x7F;                 /* SMOD = 0 */",
    "TMOD = (TMOD & 0x0F) | 0x20;  /* 定时器1 方式2 */",
    "TH1  = 0x" + th + ";",
    "TL1  = 0x" + th + ";",
    "TR1  = 1;",
    "ES   = 1;",
    "EA   = 1;",
  ].join("\n");
}
async function copyCode() {
  const code = genCode();
  try {
    await navigator.clipboard.writeText(code);
    $("calc-note").textContent = "初始化代码已复制到剪贴板";
  } catch (_) {
    const ta = document.createElement("textarea");
    ta.value = code;
    document.body.appendChild(ta);
    ta.select();
    document.execCommand("copy");
    ta.remove();
    $("calc-note").textContent = "初始化代码已复制到剪贴板";
  }
}

/* ---------------- 事件绑定 ---------------- */
$("refresh").onclick = loadPorts;
$("toggle").onclick = toggle;
$("send").onclick = send;
$("calc").onclick = runCalc;
$("copy-code").onclick = copyCode;
$("fosc").oninput = runCalc;
$("cbaud").oninput = runCalc;
$("apply-lines").onclick = async () => {
  const j = await api("/api/lines", { dtr: $("dtr").checked, rts: $("rts").checked });
  if (!j.ok) alert(j.error || "设置失败");
};
$("clear").onclick = () => { $("rx").textContent = ""; atLineStart = true; };
$("save").onclick = () => {
  const blob = new Blob([$("rx").textContent], { type: "text/plain;charset=utf-8" });
  const a = document.createElement("a");
  const d = new Date();
  const p = (n) => String(n).padStart(2, "0");
  a.href = URL.createObjectURL(blob);
  a.download = "serial-" + d.getFullYear() + p(d.getMonth() + 1) + p(d.getDate()) + "-" +
    p(d.getHours()) + p(d.getMinutes()) + p(d.getSeconds()) + ".txt";
  a.click();
};
$("tx").addEventListener("keydown", (e) => {
  if (e.key === "Enter" && !e.shiftKey) {
    e.preventDefault();
    send();
  } else if (e.key === "ArrowUp" && !e.shiftKey && !$("tx").value.includes("\n")) {
    e.preventDefault();
    histMove(1);
  } else if (e.key === "ArrowDown" && !e.shiftKey) {
    e.preventDefault();
    histMove(-1);
  }
});

let timer = null;
function updateTimer() {
  if (timer) { clearInterval(timer); timer = null; }
  if ($("timed").checked) {
    const ms = Math.max(50, Number($("interval").value) || 1000);
    timer = setInterval(send, ms);
  }
}
$("timed").onchange = updateTimer;
$("interval").onchange = updateTimer;
window.addEventListener("beforeunload", () => { if (timer) clearInterval(timer); });

/* ---------------- 启动 ---------------- */
loadPorts();
connectSSE();
runCalc();
setInterval(async () => {
  try { setStatus(await api("/api/status")); } catch (_) {}
}, 2000);
</script>
</body>
</html>
'''


if __name__ == "__main__":
    sys.exit(main())
