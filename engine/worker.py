"""One process per job. UTF-8 JSON on stdin/stdout, model paths relative to app."""

import contextlib
import json
import os
import re
import sys
import tempfile
import time
import traceback
from pathlib import Path

BASE = Path(__file__).resolve().parent.parent
last = None


def notify(percent, stage, **extra):
    global last
    key = (percent, stage)
    if last == key and not extra:
        return
    last = key
    print(
        json.dumps(dict(percent=min(int(percent), 100), stage=stage, **extra), ensure_ascii=False),
        flush=True,
    )


def terms_from(raw):
    prompt = []
    fixes = {}
    for line in raw.splitlines():
        line = line.strip()
        if not line:
            continue
        first, sep, second = line.partition("=")
        if sep and first.strip() and second.strip():
            fixes[first.strip()] = second.strip()
            prompt.append(second.strip())
        elif not sep:
            prompt.append(first)
    return "，".join(prompt)[:420], fixes


def normalize(text, fixes):
    text = re.sub(r"<\|[^>]*\|>", "", text).strip()
    text = re.sub(r"[\r\n\t ]+", " ", text)
    if fixes:
        # One substitution pass, so the output of a rule cannot trigger another.
        text = re.sub(
            "|".join(map(re.escape, sorted(fixes, key=len, reverse=True))), lambda m: fixes[m[0]], text
        )
    if text and text[-1] not in "…。！？，、.,!?;；：:）”」]］":
        if re.search(r"[\u3400-\u9fff]", text):
            text += "？" if text.endswith(("吗", "么", "呢", "是不是", "对不对")) else "。"
        else:
            text += "."
    return text


def add_pauses(text, tokens, timestamps, language):
    """Use long gaps as weak punctuation evidence without editing the spoken words."""
    if (
        language not in ("zh", "yue", "auto")
        or len(text) < 10
        or not re.search(r"[\u3400-\u9fff]", text)
        or len(tokens) != len(timestamps)
        or "".join(tokens).strip() != text.strip()
    ):
        return text
    out = []
    last = 0
    for i, item in enumerate(tokens):
        if (
            i - last >= 4
            and i < len(tokens) - 1
            and timestamps[i] - timestamps[i - 1] >= 0.5
            and item.strip()
            and tokens[i - 1].strip()
            and not re.search(r"[，。！？!?.,]$", tokens[i - 1])
            and (re.search(r"[\u3400-\u9fff]", tokens[i - 1]) or re.search(r"[\u3400-\u9fff]", item))
        ):
            out.append("，")
            last = i
        out.append(item)
    return "".join(out).strip()


def save(path, data):
    p = Path(path)
    with tempfile.NamedTemporaryFile("w", encoding="utf-8", delete=False, dir=p.parent) as fp:
        tmp = Path(fp.name)
        json.dump(data, fp, ensure_ascii=False, indent=1)
    try:
        os.replace(tmp, p)
    finally:
        tmp.unlink(missing_ok=True)


def transcribe(job, folder):
    started = time.monotonic()
    notify(1, "载入本地语音模型")
    import audio
    import numpy as np
    import refine
    from audio import SR, so

    mode = job.get("mode", "standard")
    pair = job.get("speakers", "pair")
    if mode not in ("fast", "standard", "high"):
        raise ValueError("未知转写模式")
    if mode == "high" and not refine.ready():
        raise ValueError("请先安装高精度模型。")
    path = Path(job["source"])
    if not path.is_file():
        raise ValueError("找不到媒体文件，请重新选择。")
    notify(3, "解码音轨 · 16 kHz")
    x = audio.extract(str(path), folder)
    duration = len(x) / SR
    if x.max() < 0.0001 and x.min() > -0.0001:
        raise ValueError("音轨为静音，请选择包含说话声的录音或视频。")
    if mode == "fast":
        pair = "single"
    notify(6, "定位发言片段")
    single = pair == "single"
    if single or duration < 3.0:
        spans = audio.vad(x)
    else:
        count = {"auto": -1, "pair": 2, "two": 2, "three": 3, "four": 4}.get(pair, 2)
        spans = audio.diarize(x, count, notify)
        if not spans:
            spans = audio.vad(x)
    if not spans:
        raise ValueError("没有检测到可辨认的说话声。请检查音轨或音量。")
    notify(34, "检查说话人和基频")
    labels, pitch, medians, unsure = audio.roles(x, spans, pair)
    visual = None
    if job.get("green") and not single:
        notify(36, "检查双人画面的发言绿框")
        visual = audio.green_tiles(str(path), duration, spans, notify)
    prompt, fixes = terms_from(job.get("terms", ""))
    bounds = list(audio.turns(x, spans))
    notify(45 if not single else 9, "加载 SenseVoice")
    lang = job.get("language", "zh")
    if lang not in ("zh", "auto", "en", "ja", "ko", "yue"):
        lang = "auto"
    recognizer = so.OfflineRecognizer.from_sense_voice(
        model="models/voice.onnx",
        tokens="models/tokens.txt",
        language=lang,
        use_itn=True,
        num_threads=audio.THREADS,
    )

    def decode(signal):
        st = recognizer.create_stream()
        st.accept_waveform(SR, signal)
        recognizer.decode_stream(st)
        r = st.result
        return add_pauses(r.text.strip(), r.tokens, r.timestamps, lang)

    result = dict(
        format="tingji-1",
        source=str(path.resolve()),
        duration=duration,
        mode=mode,
        speakers=pair,
        terms=job.get("terms", ""),
        language=lang,
        green=bool(job.get("green")),
        visualUsed=visual is not None,
        segments=[],
    )
    initial = 48 if mode == "high" else (10 if single else 46)
    failures = 0
    with refine.server(notify, folder) if mode == "high" else contextlib.nullcontext() as request:
        for i, (a, b, k, overlap) in enumerate(bounds):
            status = "双模型复听" if request else "语音转文字"
            if i % max(1, len(bounds) // 180) == 0:
                notify(
                    initial + int((99 - initial) * i / len(bounds)), f"{status}  {i + 1} / {len(bounds)}"
                )
            raw = x[round(SR * a) : round(SR * b)]
            if len(raw) < SR * 0.16:
                continue
            rms = float(np.sqrt(np.mean(raw**2)))
            if rms < 2.0e-5:
                continue
            # Raise quiet speech without hard clipping louder samples.
            gain = min(6.0, 0.88 / max(0.001, float(np.max(np.abs(raw)))), 0.058 / rms)
            signal = raw * max(1.0, gain)
            padded = np.pad(signal, (1600, 2400))
            text = decode(padded)
            alt = ""
            reasons = []
            if overlap:
                reasons.append("有重叠发言")
            if unsure:
                reasons.append("未能可靠区分男女声")
            if b - a < 0.75:
                reasons.append("短句")
            if rms < 0.003:
                reasons.append("音量较低")
            reason = audio.speaker_check(a, b, k, pitch, medians, visual)
            if reason:
                reasons.append(reason)
            if request and b - a >= 0.42:
                try:
                    secondary = refine.recognize(request, padded, prompt)
                    text, alt, diff = refine.compare(text, secondary, prompt, b - a, lang)
                    if diff:
                        reasons.append(diff)
                    failures = 0
                except (OSError, KeyError, ValueError, IndexError):
                    failures += 1
                    if failures >= 3:
                        raise RuntimeError("高精度引擎连续三次没有响应，请检查驱动或使用标准模式。")
                    reasons.append("复听失败")
            if not text:
                if b - a < 0.52:
                    continue
                text = "［听不清］"
                reasons.append("未识别出文字")
            text = normalize(text, fixes)
            if not text:
                continue
            result["segments"].append(
                dict(
                    start=round(a, 3),
                    end=round(b, 3),
                    who=labels[k],
                    text=text,
                    alt=alt,
                    reason="、".join(reasons),
                    review=bool(reasons),
                )
            )
    if not result["segments"] or all(s["text"] == "［听不清］" for s in result["segments"]):
        raise ValueError("未识别到有效语音，请换用包含清晰人声的媒体文件。")
    result["elapsed"] = round(time.monotonic() - started, 2)
    save(job["out"], result)
    notify(100, "转写完成", count=len(result["segments"]), elapsed=result["elapsed"])


def download():
    from assets import A, fetch

    keys = ("proj", "model")
    total = sum(A[k][1] for k in keys)
    done = 0

    def progress(k, n, size, msg):
        info = "网络波动，正在重试" if msg.startswith("retry") else "下载并校验模型"
        notify(int(99 * (done + n) / total), f"{info}  {(done + n) / 1e9:.2f} / {total / 1e9:.2f} GB")

    for key in keys:
        fetch(key, "models/qwen", progress, 8, 10)
        done += A[key][1]
    notify(100, "高精度模型已就绪")


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    raw = Path(sys.argv[1]).read_bytes() if len(sys.argv) > 1 else sys.stdin.buffer.read()
    job = json.loads(raw.decode("utf-8-sig"))
    os.chdir(BASE)
    op = job.get("action", "transcribe")
    if op == "download":
        download()
    elif op == "export":
        import export

        paths = export.write(job["project"], job["out"], job["formats"])
        notify(100, "导出完成", paths=paths)
    elif op == "transcribe":
        with tempfile.TemporaryDirectory(prefix="TingJi-") as folder:
            transcribe(job, folder)
    else:
        raise ValueError("无法识别的任务。")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        traceback.print_exc(file=sys.stderr)
        notify(0, "未完成", error=str(exc) or type(exc).__name__)
        sys.exit(1)
