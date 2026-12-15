"""Run with CPython 3.12. Uses no installed models or network services."""

import json
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from xml.etree.ElementTree import fromstring

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "engine"))
import export
import worker


class Engine(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.base = Path(self.tmp.name) / "测试 名称.v1"
        self.p = {
            "source": "会议 & 议程.mp4",
            "segments": [
                dict(start=1.111, end=2.099, who="小陈", text="你好，A < B & C。", review=True),
                dict(start=2, end=3.01, who="A", text="嗯。"),
                dict(start=3661.5, end=3662.01, who="女声", text="test"),
            ],
        }

    def tearDown(self):
        self.tmp.cleanup()

    def test_all(self):
        doc, txt, srt, vtt = map(Path, export.write(self.p, self.base, ["docx", "txt", "srt", "vtt"]))
        self.assertIn("小陈  你好，A < B & C。", txt.read_text(encoding="utf-8-sig"))
        cues = srt.read_text(encoding="utf-8-sig")
        self.assertIn("00:00:01,111 --> 00:00:02,000", cues)
        self.assertIn("01:01:01,500", cues)
        web = vtt.read_text(encoding="utf8")
        self.assertTrue(web.startswith("WEBVTT\n\n"))
        self.assertIn("&lt; B &amp; C", web)
        with zipfile.ZipFile(doc) as z:
            self.assertIsNone(z.testzip())
            xml = fromstring(z.read("word/document.xml"))
            self.assertIn("你好，A < B & C。", "".join(xml.itertext()))

    def test_no_clobber(self):
        old = Path(str(self.base) + ".txt")
        old.write_bytes(b"old")
        with self.assertRaises(FileExistsError):
            export.write(self.p, self.base, ["docx", "txt"])
        self.assertEqual(old.read_bytes(), b"old")
        self.assertFalse(Path(str(self.base) + ".docx").exists())

    def test_invalid(self):
        with self.assertRaises(ValueError):
            export.write(dict(self.p, segments=[]), self.base, ["docx"])
        with self.assertRaises(ValueError):
            export.write(self.p, self.base, ["foo"])
        self.p["segments"][0]["end"] = 0
        with self.assertRaises(ValueError):
            export.rows_of(self.p)

    def test_terms(self):
        hint, terms = worker.terms_from("QWidget\n回掉=回调\nwin=窗口\n窗口=window\n")
        self.assertIn("QWidget", hint)
        self.assertEqual(worker.normalize("win 和 回掉", terms), "窗口 和 回调。")
        self.assertEqual(worker.normalize("好了吗", terms), "好了吗？")

    def test_project(self):
        worker.save(self.base, self.p)
        self.assertEqual(json.loads(self.base.read_text(encoding="utf-8")), self.p)


if __name__ == "__main__":
    unittest.main()
