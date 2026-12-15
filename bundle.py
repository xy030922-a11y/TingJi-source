"""Build the offline runtime next to a windeployqt output. CPython 3.12 x64."""

import argparse
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

src = Path(__file__).resolve().parent
sys.path.insert(0, str(src / "engine"))
import assets


def runtime(cache, dst, ff, crt):
    for sub in ("runtime", "tools", "models", "llama", "licenses"):
        (dst / sub).mkdir(parents=True, exist_ok=True)

    def asset(key):
        return assets.fetch(key, cache, mb=4)

    with zipfile.ZipFile(asset("embed")) as z:
        z.extractall(dst / "runtime")
    (dst / "runtime/python312._pth").write_text(
        "python312.zip\n.\nLib\\site-packages\n..\\engine\n", encoding="ascii"
    )
    lib = cache / "site"
    if not (lib / "sherpa_onnx").exists():
        subprocess.check_call(
            [
                sys.executable,
                "-m",
                "pip",
                "install",
                "--no-deps",
                "--only-binary=:all:",
                "--target",
                str(lib),
                "-r",
                str(src / "requirements.txt"),
            ]
        )
    shutil.copytree(
        lib,
        dst / "runtime/Lib/site-packages",
        dirs_exist_ok=True,
        ignore=shutil.ignore_patterns(
            "Scripts", "bin", "__pycache__", "*.pyc", "tests", "*.lib", "*.h", "*.hpp"
        ),
    )
    for f in (ff / "bin").iterdir():
        if f.suffix == ".dll" or f.name in ("ffmpeg.exe", "ffprobe.exe"):
            shutil.copy2(f, dst / "tools")
    shutil.copy2(ff / "LICENSE", dst / "licenses/ffmpeg-LICENSE.txt")
    for f in crt.glob("*.dll"):
        for sub in ("", "runtime", "llama"):
            shutil.copy2(f, dst / sub)
    with zipfile.ZipFile(asset("llama")) as z:
        for f in z.namelist():
            if f.endswith(".dll") or f == "llama-server.exe" or "LICENSE" in f:
                z.extract(f, dst / "llama")
    for key in ("vad", "spk"):
        shutil.copy2(asset(key), dst / "models" / (key + ".onnx"))
    for key, valid in [
        ("seg", {"model.onnx": "seg.onnx"}),
        ("voice", {"model.int8.onnx": "voice.onnx", "tokens.txt": "tokens.txt"}),
    ]:
        with tarfile.open(asset(key), "r|bz2") as t:
            for member in t:
                if not member.isfile():
                    continue
                name = Path(member.name).name
                if name in valid:
                    out = dst / "models" / valid[name]
                elif name.startswith(("LICENSE", "README", "NOTICE")):
                    out = dst / "licenses" / (key + "-" + name)
                else:
                    continue
                with t.extractfile(member) as file, out.open("wb") as fp:
                    shutil.copyfileobj(file, fp)
    assert all(
        (dst / "models" / i).is_file()
        for i in ("seg.onnx", "spk.onnx", "voice.onnx", "tokens.txt", "vad.onnx")
    )
    update(dst)


def update(dst):
    shutil.copytree(
        src / "engine",
        dst / "engine",
        dirs_exist_ok=True,
        ignore=shutil.ignore_patterns("__pycache__", "*.pyc"),
    )
    for f in ("使用说明.txt", "第三方组件.txt"):
        if (src / f).exists():
            shutil.copy2(src / f, dst)
    if (src / "licenses").is_dir():
        shutil.copytree(src / "licenses", dst / "licenses", dirs_exist_ok=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    for opt in ("cache", "dest", "ffmpeg", "crt"):
        p.add_argument("--" + opt, type=Path, required=True)
    a = p.parse_args()
    runtime(a.cache, a.dest, a.ffmpeg, a.crt)
