"""Check every caption and paragraph against the source project."""

import html
import json
import re
import sys
import zipfile
from pathlib import Path
from xml.etree.ElementTree import fromstring

p = json.loads(Path(sys.argv[1]).read_text(encoding="utf8"))
base = sys.argv[2]
rows = p["segments"]
raw = Path(base + ".txt").read_text(encoding="utf-8-sig").splitlines()
txt = [x[11:] for x in raw if re.match(r"^\[\d\d:\d\d:\d\d\] ", x)]
with zipfile.ZipFile(base + ".docx") as z:
    assert z.testzip() is None
    root = fromstring(z.read("word/document.xml"))
    paras = ["".join(x.itertext()) for x in root.findall(".//{*}p")]
    doc = [s[12:] for s in paras if re.match(r"^\d\d:\d\d:\d\d    ", s)]
assert len(txt) == len(doc) == len(rows)


def ms(s):
    h, m, s, n = map(int, re.split("[:,.]", s))
    return ((h * 60 + m) * 60 + s) * 1000 + n


for ext in ["srt", "vtt"]:
    parts = Path(base + "." + ext).read_text(encoding="utf-8-sig").strip().split("\n\n")
    if ext == "vtt":
        assert parts.pop(0) == "WEBVTT"
    assert len(parts) == len(rows)
    last = 0
    for i, (block, r) in enumerate(zip(parts, rows)):
        t = block.splitlines()
        if ext == "srt":
            assert int(t.pop(0)) == i + 1
        assert len(t) == 2
        a, b = map(ms, t[0].split(" --> "))
        assert last <= a < b and a == round(r["start"] * 1000) and b == round(r["end"] * 1000)
        last = b
        assert (html.unescape(t[1]) if ext == "vtt" else t[1]) == r["who"] + "：" + r["text"]
        assert txt[i] == r["who"] + "  " + r["text"]
        assert doc[i] == r["who"] + "    " + r["text"]
print("Verified", len(rows), "cues in TXT, DOCX, SRT and VTT")
