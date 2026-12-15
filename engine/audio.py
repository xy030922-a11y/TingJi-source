"""Signal processing, speaker turns and optional active-tile evidence."""

import os
import subprocess
from collections import Counter
from pathlib import Path

import numpy as np
import sherpa_onnx as so

SR = 16000
FF = "tools/ffmpeg.exe"
HIDDEN = getattr(subprocess, "CREATE_NO_WINDOW", 0)
THREADS = max(1, min(4, (os.cpu_count() or 4) // 2))


def extract(source, folder):
    path = Path(folder) / "audio.pcm"
    args = [
        FF,
        "-v",
        "error",
        "-nostdin",
        "-i",
        source,
        "-map",
        "0:a:0",
        "-af",
        "aresample=16000:async=1:first_pts=0",
        "-ac",
        "1",
        "-ar",
        "16000",
        "-c:a",
        "pcm_s16le",
        "-f",
        "s16le",
        str(path),
    ]
    p = subprocess.run(args, creationflags=HIDDEN, capture_output=True)
    if p.returncode:
        detail = p.stderr.decode("utf8", "replace").strip()
        if "matches no streams" in detail:
            raise ValueError("文件没有音轨，请更换有声音的视频或录音。")
        raise ValueError("音频解码失败，请检查文件、磁盘空间和格式。\n" + detail[-280:])
    if path.stat().st_size < SR // 2:
        raise ValueError("音频太短，无法转写。")
    x = np.fromfile(path, dtype="<i2").astype(np.float32)
    x /= 32768
    path.unlink()
    return x


def vad(x):
    cfg = so.VadModelConfig()
    s = cfg.silero_vad
    s.model = "models/vad.onnx"
    s.threshold = 0.35
    s.min_speech_duration = 0.16
    s.min_silence_duration = 0.42
    s.max_speech_duration = 16
    detector = so.VoiceActivityDetector(cfg, buffer_size_in_seconds=60)
    spans = []
    for i in range(0, len(x), 512):
        detector.accept_waveform(x[i : i + 512])
        if i + 512 >= len(x):
            detector.flush()
        while not detector.empty():
            r = detector.front
            spans.append((max(0.0, r.start / SR), min(len(x) / SR, (r.start + len(r.samples)) / SR), 0))
            detector.pop()
    return spans


def diarize(x, count, report):
    cfg = so.OfflineSpeakerDiarizationConfig(
        segmentation=so.OfflineSpeakerSegmentationModelConfig(
            pyannote=so.OfflineSpeakerSegmentationPyannoteModelConfig(model="models/seg.onnx"),
            num_threads=THREADS,
        ),
        embedding=so.SpeakerEmbeddingExtractorConfig(model="models/spk.onnx", num_threads=THREADS),
        clustering=so.FastClusteringConfig(num_clusters=count, threshold=0.5),
        min_duration_on=0.12,
        min_duration_off=0.25,
    )
    worker = so.OfflineSpeakerDiarization(cfg)

    def progress(done, total):
        report(7 + int(done / max(total, 1) * 26), "分析声纹与发言时间")
        return 0

    result = worker.process(x, callback=progress).sort_by_start_time()
    return [
        (max(0.0, p.start), min(len(x) / SR, p.end), p.speaker)
        for p in result
        if p.end - p.start >= 0.13
    ]


def pitch_track(x):
    import parselmouth as pm

    track = np.zeros(len(x) // 160 + 1)
    for i in range(0, len(track), 6000):
        a = max(i - 100, 0)
        raw = x[a * 160 : (i + 6100) * 160]
        if len(raw) < 1600:
            continue
        pitch = pm.Sound(raw, sampling_frequency=SR).to_pitch_ac(
            time_step=0.01,
            pitch_floor=76,
            pitch_ceiling=435,
            silence_threshold=0.007,
            voicing_threshold=0.47,
        )
        track[a + np.rint(pitch.xs() * 100).astype(int)] = pitch.selected_array["frequency"]
    return track


def voiced(track, a, b):
    z = track[int(a * 100) : int(b * 100)]
    return z[z > 0]


def roles(x, spans, kind):
    ids = sorted(set(s[2] for s in spans))
    labels = {k: f"说话人 {idx + 1}" for idx, k in enumerate(ids)}
    if kind == "single":
        return {0: "发言人"}, None, {}, False
    if kind != "pair":
        return labels, None, {}, False
    track = pitch_track(x)
    medians = {}
    for k in ids:
        z = np.concatenate([voiced(track, a, b) for a, b, j in spans if j == k])
        if len(z) > 30:
            medians[k] = float(np.median(z))
    # Never force a male/female mapping if there is no reliable pair of pitch clusters.
    if len(medians) != 2 or max(medians.values()) - min(medians.values()) < 16:
        return labels, track, medians, True
    low, high = sorted(medians, key=medians.get)
    labels[low], labels[high] = "男声", "女声"
    return labels, track, medians, False


def green_tiles(source, duration, spans, report):
    """Use vertical green edges only if the recording establishes a reliable mapping."""
    if len(set(j for a, b, j in spans)) != 2:
        return None
    votes = []
    for gpu in (True, False):
        args = [FF, "-nostdin", "-v", "error", "-threads", "3"]
        if gpu:
            args += ["-hwaccel", "cuda", "-hwaccel_output_format", "cuda"]
        filt = (
            "fps=3,"
            + ("hwdownload,format=nv12," if gpu else "")
            + "scale=480:270:flags=area,format=rgb24"
        )
        args += ["-i", source, "-an", "-vf", filt, "-f", "rawvideo", "pipe:1"]
        with subprocess.Popen(
            args, creationflags=HIDDEN, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL
        ) as p:
            while len(buf := p.stdout.read(480 * 270 * 3)) == 480 * 270 * 3:
                r, g, b = (
                    np.frombuffer(buf, dtype=np.uint8)
                    .reshape(270, 480, 3)[::3]
                    .astype(np.int16)
                    .transpose(2, 0, 1)
                )
                vals = ((g - r > 10) & (g - b > 10) & (g < 170)).sum(0)
                edges = np.flatnonzero(vals >= 29)
                side = -1
                if 2 <= len(edges) <= 16 and 62 < edges[-1] - edges[0] < 246:
                    ctr = (edges[-1] + edges[0]) / 2
                    if abs(ctr - 240) > 18:
                        side = int(ctr > 240)
                votes.append(side)
                if len(votes) % 60 == 0:
                    report(36 + int(min(1, len(votes) / (3 * duration)) * 8), "检查双人画面的发言绿框")
        if p.returncode == 0 and votes:
            break
        votes = []
    if not votes:
        return None
    mapping = {}
    for j in set(z for a, b, z in spans):
        cnt = Counter(
            v
            for a, b, k in spans
            if k == j and b - a >= 1.4
            for v in votes[int(3 * (a + 0.35)) : int(3 * b)]
            if v >= 0
        )
        if sum(cnt.values()) < 7 or max(cnt.values()) < 0.75 * sum(cnt.values()):
            return None
        mapping[cnt.most_common(1)[0][0]] = j
    if len(mapping) != 2:
        return None
    return [mapping.get(s, -1) for s in votes]


def turns(x, spans):
    """Keep single-track subtitle times ordered. Mark overlapping voices for listening."""
    duration = len(x) / SR
    start = 0
    merged = []
    for a, b, k in spans:
        flag = False
        if merged:
            prev = merged[-1]
            if k == prev[2] and a - prev[1] < 0.53 and b - prev[0] < 13:
                prev[1] = max(b, prev[1])
                continue
            if a < prev[1]:
                if prev[1] - a > 0.12:
                    prev[3] = flag = True
                if b <= prev[1] + 0.13:
                    continue
                a = prev[1] = max(prev[0] + 0.08, (prev[1] + a) / 2)
        if b - a > 0.12:
            merged.append([a, b, k, flag])
    for i, (a, b, k, flag) in enumerate(merged):
        a = max(start, a - 0.11)
        b = min(b + 0.15, duration, (merged[i + 1][0] + b) / 2 if i + 1 < len(merged) else duration)
        # Split long turns at a low-energy boundary between 8 and 14 seconds.
        while b - a > 15:
            begin = int((a + 8) * SR)
            window = x[begin : begin + 6 * SR].reshape(-1, 160)
            power = np.mean(window**2, axis=1)
            cost = np.convolve(power, np.ones(17), mode="valid")
            mid = a + 8 + (np.argmin(cost) + 8) / 100
            yield a, mid, k, flag
            a = mid
        if b - a > 0.1:
            yield a, b, k, flag
        start = b


def speaker_check(a, b, k, track, medians, tile):
    if tile:
        usable = Counter(t for t in tile[round(3 * a) : round(3 * b)] if t >= 0)
        if sum(usable.values()) >= 3 and usable[k] < 0.3 * sum(usable.values()):
            return "画面提示与声纹不同"
    if track is not None and k in medians and len(medians) == 2:
        z = voiced(track, a, b)
        if len(z) >= 20:
            p = float(np.median(z))
            other = next(m for j, m in medians.items() if j != k)
            if abs(other - p) + 21 < abs(medians[k] - p):
                return "音高与声纹分组不一致"
    return ""
