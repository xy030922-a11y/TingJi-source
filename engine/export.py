"""Export the edited record. All formats share the same text and speaker labels."""

import re
from html import escape
from io import BytesIO
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


def clock(ms, sub=""):
    t, msec = divmod(ms, 1000)
    minutes, sec = divmod(t, 60)
    h, m = divmod(minutes, 60)
    return f"{h:02d}:{m:02d}:{sec:02d}" + (f"{sub}{msec:03d}" if sub else "")


def clean(s):
    return re.sub(r"[\x00-\x1f\uffff\ufffe]+", " ", s).strip()


def rows_of(p):
    rows = []
    for seg in p["segments"]:
        a, b = round(1000 * seg["start"]), round(1000 * seg["end"])
        who = clean(seg["who"]) or "发言人"
        text = clean(seg["text"])
        if not text:
            continue
        if a < 0 or b <= a:
            raise ValueError("时间区间无效，请校正第 %d 行。" % (len(rows) + 1))
        rows.append((a, b, who, text, clean(seg.get("chapter", ""))))
    if not rows:
        raise ValueError("请先生成转写内容。")
    return sorted(rows, key=lambda x: x[0])


def subtitles(rows, vtt=False):
    sep = "." if vtt else ","
    out = ["WEBVTT", ""] if vtt else []
    end = 0
    for i, (a, b, who, text, _) in enumerate(rows, 1):
        a = max(end, a)
        nxt = rows[i][0] if i < len(rows) else b
        b = max(a + 1, min(b, nxt))
        if not vtt:
            out.append(str(i))
        out.append(f"{clock(a, sep)} --> {clock(b, sep)}")
        content = f"{who}：{text}"
        out.extend([escape(content, quote=False) if vtt else content, ""])
        end = b
    return "\n".join(out) + "\n"


def document(title, rows):
    # Editable WordprocessingML. No Office installation or COM required.
    stream = BytesIO()
    w = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
    rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/"

    def run(t, color="17263A", sz=22, bold=False):
        return (
            f'<w:r><w:rPr><w:rFonts w:ascii="Calibri" w:hAnsi="Calibri" w:eastAsia="微软雅黑"/>'
            f'<w:color w:val="{color}"/><w:sz w:val="{sz}"/>'
            + ("<w:b/>" if bold else "")
            + '</w:rPr><w:t xml:space="preserve">'
            + escape(t)
            + "</w:t></w:r>"
        )

    def para(body, after=120, before=0, props=""):
        return (
            f'<w:p><w:pPr>{props}<w:spacing w:before="{before}" w:after="{after}" '
            f'w:line="362" w:lineRule="auto"/></w:pPr>{body}</w:p>'
        )

    parts = [
        para(run("听记    /    会议转写", "087E79", 22, True), 170, 0, "<w:keepNext/>"),
        para(run(title, "122844", 36, True), 120, 0, "<w:keepNext/>"),
        para(
            run(
                f"{len(rows)} 条发言    ·    {len(set(r[2] for r in rows))} 个标签    ·    时间按原音轨标注",
                "617080",
                20,
            ),
            300,
        ),
    ]
    colors = ["08796F", "504DB0", "B2562E", "2B6597", "704A6F"]
    roles = {}
    for a, b, who, text, chapter in rows:
        if chapter:
            parts.append(
                para(
                    run(chapter, "184560", 26, True), 130, 220, '<w:keepNext/><w:outlineLvl w:val="0"/>'
                )
            )
        c = roles.setdefault(who, colors[len(roles) % len(colors)])
        parts.append(
            para(
                run(clock(a) + "    ", "708096", 19) + run(who + "    ", c, 21, True) + run(text),
                135,
                0,
                "<w:widowControl/>",
            )
        )
    parts.append(
        '<w:sectPr><w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1250" w:bottom="1250" w:left="1390" w:right="1390"/></w:sectPr>'
    )
    with ZipFile(stream, "w", ZIP_DEFLATED) as z:
        z.writestr(
            "[Content_Types].xml",
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
            '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
            '<Default Extension="xml" ContentType="application/xml"/>'
            '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>'
            "</Types>",
        )
        z.writestr(
            "_rels/.rels",
            '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            f'<Relationship Id="rId1" Type="{rel}officeDocument" Target="word/document.xml"/></Relationships>',
        )
        z.writestr(
            "word/document.xml",
            f'<w:document xmlns:w="{w}"><w:body>' + "".join(parts) + "</w:body></w:document>",
        )
    return stream.getvalue()


def write(project, out, formats):
    rows = rows_of(project)
    title = clean(Path(project["source"]).stem)
    base = Path(out)
    if not formats:
        raise ValueError("请选择至少一种导出格式。")
    contents = {}
    for fmt in formats:
        if fmt == "docx":
            content = document(title, rows)
        elif fmt in ("vtt", "srt"):
            content = subtitles(rows, fmt == "vtt").encode("utf-8" if fmt == "vtt" else "utf-8-sig")
        elif fmt == "txt":
            lines = [title, ""]
            for a, b, who, text, chapter in rows:
                if chapter:
                    lines.extend(["", "【" + chapter + "】"])
                lines.append(f"[{clock(a)}] {who}  {text}")
            content = ("\r\n".join(lines) + "\r\n").encode("utf-8-sig")
        else:
            raise ValueError("不支持的格式")
        contents[Path(str(base) + "." + fmt)] = content
    # Never replace a file that is already in the destination folder.
    created = []
    try:
        for path, data in contents.items():
            with path.open("xb") as fp:
                created.append(path)
                fp.write(data)
    except BaseException:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    return list(map(str, created))
