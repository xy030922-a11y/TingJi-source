"""Local model manager. Network is used only for explicitly requested public packages."""

import concurrent.futures
import hashlib
import os
import random
import shutil
import sys
import threading
import time
import urllib.request
from pathlib import Path

G = "https://github.com/k2-fsa/sherpa-onnx/releases/download/"
L = "https://github.com/ggml-org/llama.cpp/releases/download/b13304/"
M = "https://www.modelscope.cn/models/ggml-org/Qwen3-ASR-1.7B-GGUF/resolve/master/"
A = {
    "voice": (
        G + "asr-models/sherpa-onnx-sense-voice-zh-en-ja-ko-yue-int8-2025-09-09.tar.bz2",
        165783878,
        "7305f7905bfcf77fa0b39388a313f3da35c68d971661a65475b56fb2162c8e63",
    ),
    "spk": (
        G + "speaker-recongition-models/3dspeaker_speech_campplus_sv_zh_en_16k-common_advanced.onnx",
        28281165,
        "53cab20ba8f2eb2f6e2d89ecc18e88ef3222169b61b4419cbc13666744a4574b",
    ),
    "seg": (
        G + "speaker-segmentation-models/sherpa-onnx-pyannote-segmentation-3-0.tar.bz2",
        6958444,
        "24615ee884c897d9d2ba09bb4d30da6bb1b15e685065962db5b02e76e4996488",
    ),
    "vad": (
        G + "asr-models/silero_vad.onnx",
        643854,
        "9e2449e1087496d8d4caba907f23e0bd3f78d91fa552479bb9c23ac09cbb1fd6",
    ),
    "embed": (
        "https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip",
        11133606,
        "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3",
    ),
    "llama": (
        L + "llama-b13304-bin-win-vulkan-x64.zip",
        30533185,
        "d1921e88a33f0d43b6a81cfd2703cecb46fa418c3a126834a6bcf7314f21f1ef",
    ),
    "proj": (
        M + "mmproj-Qwen3-ASR-1.7B-Q8_0.gguf",
        355709376,
        "24eaf9a96fa94fe36ed0c1de68d44cccdb3f2229ee614e5b1b5bab951bc37883",
    ),
    "model": (
        M + "Qwen3-ASR-1.7B-Q8_0.gguf",
        2165035232,
        "cd5f5ce9d7c9c03ff47d54d7f2726e63a39e61e3001640c5d08b6e4d3aed1e6d",
    ),
}


def name(k):
    return A[k][0].rsplit("/", 1)[-1]


def sha(p):
    with open(p, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def fetch(k, folder, report=print, workers=5, mb=6):
    url, N, digest = A[k]
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    dst = folder / name(k)
    if dst.is_file() and dst.stat().st_size == N and (not digest or sha(dst) == digest):
        report(k, N, N, "ok")
        return dst
    chunks = folder / (name(k) + ".parts")
    chunks.mkdir(exist_ok=True)
    width = mb * 1048576
    sizes = {i: min(width, N - i) for i in range(0, N, width)}
    if shutil.disk_usage(folder).free < N * 1.05:
        raise RuntimeError("磁盘可用空间不足")
    lock = threading.Lock()
    done = 0
    fail = threading.Event()

    def worker(start):
        nonlocal done
        size = sizes[start]
        part = chunks / str(start)
        for trial in range(12):
            if fail.is_set():
                return
            try:
                offset = part.stat().st_size if part.exists() else 0
                if offset == size:
                    break
                if offset > size:
                    part.unlink()
                    offset = 0
                left = start + offset
                right = start + size - 1
                req = urllib.request.Request(
                    url,
                    headers={
                        "Range": f"bytes={left}-{right}",
                        "User-Agent": "TingJi/1.0",
                        "Accept-Encoding": "identity",
                    },
                )
                with urllib.request.urlopen(req, timeout=40) as res:
                    if res.status != 206 or not res.getheader("Content-Range", "").startswith(
                        f"bytes {left}-{right}/"
                    ):
                        raise IOError("服务器不支持断点续传")
                    with part.open("ab") as f:
                        last = time.monotonic()
                        amount = 0
                        while not fail.is_set():
                            data = res.read(64 * 1024)
                            if not data:
                                break
                            f.write(data)
                            amount += len(data)
                            if time.monotonic() - last > 80:
                                if amount < 512 * 1024:
                                    raise TimeoutError("网络速度过低")
                                amount = 0
                                last = time.monotonic()
                if part.stat().st_size != size:
                    raise IOError("片段未下载完整")
                break
            except Exception as e:
                if trial == 11:
                    fail.set()
                    raise
                report(k, done, N, "retry " + str(trial + 1) + " " + str(e)[:90])
                time.sleep(min(8, 1 + trial) + random.random())
        with lock:
            done += size
            report(k, done, N, "downloading")

    with concurrent.futures.ThreadPoolExecutor(workers) as pool:
        for f in concurrent.futures.as_completed(pool.submit(worker, i) for i in sizes):
            f.result()
    tmp = dst.with_suffix(dst.suffix + ".new")
    with tmp.open("wb") as dest:
        for i in sizes:
            with (chunks / str(i)).open("rb") as f:
                shutil.copyfileobj(f, dest, 1048576)
    h = sha(tmp)
    if digest and h != digest:
        tmp.unlink()
        for i in sizes:
            (chunks / str(i)).unlink(missing_ok=True)
        raise RuntimeError("模型校验失败，请重试。")
    os.replace(tmp, dst)
    for i in sizes:
        (chunks / str(i)).unlink(missing_ok=True)
    try:
        chunks.rmdir()
    except OSError:
        pass
    report(k, N, N, "verified " + h)
    return dst


if __name__ == "__main__":
    out = Path(sys.argv[1])
    keys = sys.argv[2:]

    def job(k):
        fetch(
            k,
            out,
            lambda *a: print(time.strftime("%H:%M:%S"), *a, flush=True),
            4 if k == "voice" else 2,
            4,
        )

    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(job, keys))
