"""Optional Qwen3-ASR recognition through a private, short-lived local server."""

import base64
import contextlib
import difflib
import io
import json
import re
import secrets
import socket
import subprocess
import time
import urllib.request
import wave
from pathlib import Path

import numpy as np
from assets import A, name
from audio import HIDDEN, SR


def ready():
    for k in ("proj", "model"):
        f = Path("models/qwen") / name(k)
        if not f.is_file() or f.stat().st_size != A[k][1]:
            return False
    return True


@contextlib.contextmanager
def server(report, folder):
    if not ready():
        raise ValueError("高精度模型尚未安装，请先下载，或使用标准模式。")
    key = secrets.token_hex(24)
    # Keep audio on loopback even on computers using an HTTP proxy.
    client = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def request(route, payload=None, timeout=3):
        r = urllib.request.Request(
            f"http://127.0.0.1:{port}" + route,
            None if payload is None else json.dumps(payload).encode(),
            headers={"Content-Type": "application/json", "Authorization": "Bearer " + key},
        )
        with client.open(r, timeout=timeout) as result:
            return json.load(result)

    args = [
        "llama/llama-server.exe",
        "-m",
        "models/qwen/" + name("model"),
        "--mmproj",
        "models/qwen/" + name("proj"),
        "--host",
        "127.0.0.1",
        "--api-key",
        key,
        "--no-webui",
        "--offline",
        "--no-warmup",
        "-np",
        "1",
        "-c",
        "4096",
        "-t",
        "5",
        "-a",
        "asr",
        "--jinja",
    ]
    with (Path(folder) / "local.log").open("wb") as log:
        for gpu in (True, False):
            with socket.socket() as s:
                s.bind(("127.0.0.1", 0))
                port = s.getsockname()[1]
            report(46 if gpu else 47, "启动本地 Qwen3-ASR · " + ("Vulkan" if gpu else "CPU"))
            extra = (
                ["--device", "Vulkan0", "-ngl", "99"]
                if gpu
                else ["--device", "none", "-ngl", "0", "--no-mmproj-offload"]
            )
            proc = subprocess.Popen(
                args + ["--port", str(port)] + extra,
                stdin=subprocess.DEVNULL,
                stdout=log,
                stderr=subprocess.STDOUT,
                creationflags=HIDDEN,
            )
            try:
                started = False
                for _ in range(240):
                    if proc.poll() is not None:
                        break
                    try:
                        started = request("/health").get("status") == "ok"
                    except OSError:
                        pass
                    if started:
                        break
                    time.sleep(0.5)
                if started:
                    yield request
                    return
            finally:
                if proc.poll() is None:
                    proc.terminate()
                proc.wait(timeout=15)
        raise RuntimeError("本地高精度引擎加载失败，请检查模型、内存及运行库，或选择标准模式。")


def recognize(request, signal, prompt):
    data = io.BytesIO()
    with wave.open(data, "wb") as f:
        f.setparams((1, 2, SR, len(signal), "NONE", "PCM"))
        f.writeframes(np.clip(signal * 32768.0, -32768, 32767).astype("<i2").tobytes())
    payload = {
        "model": "asr",
        "messages": [
            {"role": "system", "content": prompt},
            {
                "role": "user",
                "content": [
                    {
                        "type": "input_audio",
                        "input_audio": {
                            "data": base64.b64encode(data.getvalue()).decode(),
                            "format": "wav",
                        },
                    }
                ],
            },
        ],
        "temperature": 0,
        "max_tokens": int(len(signal) / SR * 10 + 42),
        "seed": 123,
        "stream": False,
    }
    j = request("/v1/chat/completions", payload, timeout=160)
    obj = j["choices"][0]
    if obj.get("finish_reason") == "length":
        return ""
    return (obj["message"]["content"] or "").split("<asr_text>")[-1].strip()


def compare(text, candidate, prompt, duration, language="auto"):
    def clean(t):
        return re.sub(r"[\W_]+", "", t.lower())

    a, b = clean(text), clean(candidate)
    if not b:
        return text, "", "高精度复听无结果"
    if a == b:
        return candidate, "", ""
    if (
        language in ("zh", "yue")
        and len(re.findall(r"[\u3400-\u9fff]", a)) >= 3
        and not re.search(r"[\u3400-\u9fff]", b)
        and re.search("[a-z]", b)
    ):
        return text, candidate, "复听语言与初稿不一致"
    if (
        len(b) > max(20, duration * 13, len(a) * 2.1)
        or re.search(r"(.{2,12})\1{3}", b)
        or (len(b) > 10 and b in clean(prompt))
        or (len(a) > 10 and len(b) < 0.28 * len(a))
    ):
        return text, candidate, "高精度结果异常，已保留初稿"
    ratio = difflib.SequenceMatcher(None, a, b, autojunk=False).ratio()
    return candidate, text, "两次识别差异较大" if ratio < 0.55 else ""
