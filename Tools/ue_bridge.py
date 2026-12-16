"""UE 编辑器远程桥：在运行中的编辑器里执行任意 Python。

启动方式（编辑器 Output Log 底部的 Cmd 输入框）：
    py C:/ue_bridge.py

启动后 Output Log 会打印本机地址和 token。仅监听 127.0.0.1，
要对外访问请自己套 cloudflared / ngrok。

环境变量（可选）：
    UE_BRIDGE_PORT    监听端口，默认 8765
    UE_BRIDGE_TOKEN   访问口令，默认随机生成

接口：
    GET  /health              返回引擎版本、工程路径
    POST /exec   {"code":""} 在游戏线程执行代码，返回 stdout 与 RESULT 变量
"""

import io
import json
import os
import queue
import secrets
import sys
import threading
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

_JOBS = queue.Queue()
_NS = {"__name__": "__ue_bridge__"}
_TICK_HANDLE = None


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
        if not self.path.startswith("/health"):
            return self._reply(404, {"error": "not found"})
        if not self._authed():
            return self._reply(401, {"error": "bad token"})
        info = {"ok": True, "in_editor": unreal is not None}
        if unreal is not None:
            info["engine_version"] = unreal.SystemLibrary.get_engine_version()
            info["project_file"] = unreal.Paths.get_project_file_path()
            info["project_dir"] = unreal.Paths.project_dir()
            info["game_thread"] = _TICK_HANDLE is not None
        self._reply(200, info)

    def do_POST(self):
        if not self.path.startswith("/exec"):
            return self._reply(404, {"error": "not found"})
        if not self._authed():
            return self._reply(401, {"error": "bad token"})
        try:
            length = int(self.headers.get("Content-Length", "0"))
            payload = json.loads(self.rfile.read(length) or b"{}")
            code = payload["code"]
            timeout = float(payload.get("timeout", DEFAULT_TIMEOUT))
        except Exception as exc:
            return self._reply(400, {"ok": False, "error": f"bad request: {exc}"})

        box, done = {}, threading.Event()
        if _TICK_HANDLE is None:
            _run_code(code, box, done)
        else:
            _JOBS.put((code, box, done))
            if not done.wait(timeout):
                return self._reply(504, {"ok": False, "error": f"timeout after {timeout}s"})
        box.pop("done", None)
        self._reply(200, box)


def main():
    global _TICK_HANDLE
    if unreal is not None and hasattr(unreal, "register_slate_post_tick_callback"):
        _TICK_HANDLE = unreal.register_slate_post_tick_callback(_on_tick)

    server = ThreadingHTTPServer((HOST, PORT), Handler)
    server.daemon_threads = True
    threading.Thread(target=server.serve_forever, daemon=True).start()

    mode = "game thread" if _TICK_HANDLE is not None else "request thread"
    lines = [
        "=" * 60,
        f"ue_bridge listening on http://{HOST}:{PORT}  ({mode})",
        f"token: {TOKEN}",
        "header: X-Bridge-Token",
        "=" * 60,
    ]
    for line in lines:
        print(line)
        if unreal is not None:
            unreal.log(line)

    if unreal is None:
        server.serve_forever()


main()
