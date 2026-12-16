"""UE 编辑器远程桥：在运行中的编辑器里执行任意 Python。

启动方式（编辑器 Output Log 底部的 Cmd 输入框）：
    py C:/ue_bridge.py

启动后 Output Log 会打印本机地址和 token。仅监听 127.0.0.1，
要对外访问请自己套 cloudflared / ngrok。

环境变量（可选）：
    UE_BRIDGE_PORT    监听端口，默认 8765
    UE_BRIDGE_TOKEN   访问口令，默认随机生成

接口：
    GET  /ping                纯 Python 存活检查，不碰 unreal，任何线程都安全
    GET  /health              引擎版本、工程路径（走游戏线程）
    POST /exec   {"code":""}  在游戏线程执行代码，返回 stdout 与 RESULT 变量

注意：UE 5.x 有线程守卫，unreal 的 API 只能在游戏主线程调用。
本文件所有 unreal 调用都通过 register_slate_post_tick_callback 排队到游戏线程。
"""

import io
import json
import os
import queue
import secrets
import sys
import threading
import time
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

try:
    import unreal
except ImportError:
    unreal = None

TOKEN = os.environ.get("UE_BRIDGE_TOKEN") or secrets.token_urlsafe(18)
HOST = "127.0.0.1"
PORT = int(os.environ.get("UE_BRIDGE_PORT", "8765"))
DEFAULT_TIMEOUT = 300.0
GAME_THREAD_TIMEOUT = 30.0

_JOBS = queue.Queue()
# 执行用户代码的命名空间：预置 unreal 与常用标准库，代码里可直接用 unreal.*
_NS = {
    "__name__": "__ue_bridge__",
    "unreal": unreal,
    "io": io,
    "json": json,
    "os": os,
    "sys": sys,
    "time": time,
    "threading": threading,
    "traceback": traceback,
}
_TICK_HANDLE = None

HEALTH_CODE = """RESULT = {
    "engine_version": unreal.SystemLibrary.get_engine_version(),
    "project_file": unreal.Paths.get_project_file_path(),
    "project_dir": unreal.Paths.project_dir(),
}"""


def _run_code(code, box, done):
    out = io.StringIO()
    prev_out = sys.stdout
    try:
        sys.stdout = out
        exec(compile(code, "<ue_bridge>", "exec"), _NS)
        box["ok"] = True
        box["result"] = _NS.get("RESULT")
    except BaseException:
        box["ok"] = False
        box["error"] = traceback.format_exc()
    finally:
        sys.stdout = prev_out
        box["out"] = out.getvalue()
        done.set()


def _on_tick(_delta_seconds):
    while True:
        try:
            code, box, done = _JOBS.get_nowait()
        except queue.Empty:
            return
        _run_code(code, box, done)


def _dispatch(code, timeout):
    """把代码送到游戏线程执行；没有调度能力时退回当前线程。"""
    box, done = {}, threading.Event()
    if _TICK_HANDLE is None:
        _run_code(code, box, done)
        return box
    _JOBS.put((code, box, done))
    if not done.wait(timeout):
        return {"ok": False, "timeout": True, "error": "timeout after %ss" % timeout}
    return box


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        return

    def _reply(self, status, payload):
        body = json.dumps(payload, ensure_ascii=False, default=str).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _authed(self):
        given = self.headers.get("X-Bridge-Token", "")
        if not given and "?token=" in self.path:
            given = self.path.split("?token=", 1)[1]
        return secrets.compare_digest(given, TOKEN)

    def do_GET(self):
        if not self.path.startswith("/ping") and not self.path.startswith("/health"):
            return self._reply(404, {"error": "not found, use /ping /health /exec"})
        if not self._authed():
            return self._reply(401, {"error": "bad token"})

        if self.path.startswith("/ping"):
            return self._reply(200, {
                "ok": True,
                "in_editor": unreal is not None,
                "game_thread": _TICK_HANDLE is not None,
            })

        if unreal is None:
            return self._reply(200, {"ok": True, "in_editor": False, "game_thread": False,
                                     "note": "不在编辑器进程内运行，unreal 不可用"})

        box = _dispatch(HEALTH_CODE, GAME_THREAD_TIMEOUT)
        if box.get("timeout"):
            return self._reply(504, {"ok": False, "error": "game thread busy", "timeout": True})
        if not box.get("ok"):
            return self._reply(500, {"ok": False, "error": box.get("error"), "out": box.get("out")})
        info = {"ok": True, "in_editor": True, "game_thread": _TICK_HANDLE is not None}
        info.update(box.get("result") or {})
        self._reply(200, info)

    def do_POST(self):
        if not self.path.startswith("/exec"):
            return self._reply(404, {"error": "not found, use /ping /health /exec"})
        if not self._authed():
            return self._reply(401, {"error": "bad token"})
        try:
            length = int(self.headers.get("Content-Length", "0"))
            payload = json.loads(self.rfile.read(length) or b"{}")
            code = payload["code"]
            timeout = float(payload.get("timeout", DEFAULT_TIMEOUT))
        except Exception as exc:
            return self._reply(400, {"ok": False, "error": "bad request: %s" % exc})

        box = _dispatch(code, timeout)
        if box.get("timeout"):
            return self._reply(504, {"ok": False, "timeout": True,
                                     "error": "timeout after %ss（代码可能还在游戏线程跑）" % timeout})
        self._reply(200, box)


def _register_game_thread():
    """把 _on_tick 挂到 Slate tick 上，之后所有 unreal 调用都在游戏线程执行。"""
    if unreal is None:
        return None
    for name in ("register_slate_post_tick_callback", "register_slate_pre_tick_callback"):
        register = getattr(unreal, name, None)
        if not register:
            continue
        try:
            handle = register(_on_tick)
            unreal.log("ue_bridge: %s 已注册" % name)
            return handle
        except Exception:
            unreal.log_error("ue_bridge: %s 注册失败\n%s" % (name, traceback.format_exc()))
    unreal.log_error("ue_bridge: 找不到 Slate tick 回调，unreal API 只能在本线程调用")
    return None


def main():
    global _TICK_HANDLE
    _TICK_HANDLE = _register_game_thread()

    try:
        server = ThreadingHTTPServer((HOST, PORT), Handler)
    except OSError as exc:
        message = "ue_bridge: 端口 %s 绑定失败（%s）。可能已有一个桥在跑，重启编辑器后再试" % (PORT, exc)
        print(message)
        if unreal is not None:
            unreal.log_error(message)
        return

    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()

    mode = "game thread" if _TICK_HANDLE is not None else "request thread (unreal API 不可用)"
    lines = [
        "=" * 60,
        "ue_bridge listening on http://%s:%s  (%s)" % (HOST, PORT, mode),
        "token: %s" % TOKEN,
        "header: X-Bridge-Token",
        "=" * 60,
    ]
    for line in lines:
        print(line, flush=True)
        if unreal is not None:
            unreal.log(line)

    if unreal is None:
        server.serve_forever()


main()
