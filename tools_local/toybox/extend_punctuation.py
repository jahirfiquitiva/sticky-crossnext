"""Append typographic punctuation to the Toybox cuts without changing existing glyphs or metrics.

Adds the characters below wherever a cut lacks them, so a label that uses one stays in the
pixel font instead of switching the whole line to the fallback face. Each glyph is built from
the cut's own ASCII glyphs, so its weight and position follow the cut. The shapes are from
@loitq07's extend_vietnamese_fonts.py (CrossNext for Sticky v2.2.2).

Run after extend_spanish_fonts.py and extend_status_arrows.py. Repeated runs are byte-identical.
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
FONTS = ("toybox_10", "toybox_14", "toybox_20", "toybox_30")


def blank(w, h):
    return [[False] * w for _ in range(h)]


def stamp(rows, x, y, w, h):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            if 0 <= yy < len(rows) and 0 <= xx < len(rows[0]):
                rows[yy][xx] = True


def pen_line(rows, x0, y0, x1, y1, t):
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(n + 1):
        stamp(rows, x0 + round((x1 - x0) * i / n), y0 + round((y1 - y0) * i / n), t, t)


def widen(rows, new_w):
    w = len(rows[0])
    mid = w // 2
    return [r[:mid] + [r[mid]] * max(0, new_w - w) + r[mid:] for r in rows]


def mirror_x(rows):
    return [list(reversed(r)) for r in rows]


def rotate180(rows):
    return [list(reversed(r)) for r in reversed(rows)]


def chamfer(rows, size):
    c = 2 if size >= 14 else 1
    for x0, y0 in ((0, 0), (size - c, 0), (0, size - c), (size - c, size - c)):
        for yy in range(y0, y0 + c):
            for xx in range(x0, x0 + c):
                rows[yy][xx] = False


def extend(path):
    source = path.read_text(encoding="utf-8")
    name = path.stem
    intervals = re.search(r"static const EpdUnicodeInterval " + name + r"Intervals\[\] = \{(.*?)\};", source, re.S)
    entries = [tuple(int(n, 0) for n in row.split(",")) for row in re.findall(r"\{([^{}]+)\}", intervals[1])]
    glyphs = re.search(r"static const EpdGlyph " + name + r"Glyphs\[\] = \{(.*?)\};", source, re.S)
    metrics = [list(map(int, row.split(","))) for row in re.findall(r"\{([-\d, \t]+)\}", glyphs[1])]
    bitmap = re.search(r"static const uint8_t " + name + r"Bitmaps\[(\d+)\] = \{(.*?)\};", source, re.S)
    data = bytearray(int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]+)", bitmap[2]))

    def index(cp):
        return next((i + cp - a for a, b, i in entries if a <= cp <= b), None)

    def glyph(cp):
        g = metrics[index(cp)][:]
        w, h, offset = g[0], g[1], g[6]
        bits = [[bool(data[offset + (y * w + x) // 8] & (128 >> ((y * w + x) % 8))) for x in range(w)]
                for y in range(h)]
        return g, bits

    g_H, _ = glyph(ord("H"))
    g_I, _ = glyph(ord("I"))
    g_M, _ = glyph(ord("M"))
    g_P, _ = glyph(ord("+"))
    g_hy, hy_rows = glyph(ord("-"))
    g_dot, dot_rows = glyph(ord("."))
    g_x, x_rows = glyph(ord("x"))
    cap, stem = g_H[1], g_I[0]
    axis = g_P[4] - g_P[1] / 2

    def centered_top(h):
        return round(axis + h / 2)

    created = {}

    g = g_dot[:]
    g[4] = centered_top(len(dot_rows))
    created[0x00B7] = (dot_rows, g)

    cell = round(g_dot[2] / 16)
    rows = blank(2 * cell + len(dot_rows[0]), len(dot_rows))
    for k in range(3):
        for y, r in enumerate(dot_rows):
            for x, v in enumerate(r):
                rows[y][k * cell + x] |= v
    g = g_dot[:]
    g[2] = 3 * g_dot[2]
    created[0x2026] = (rows, g)

    g_ap, ap_rows = glyph(ord("'"))
    g_q, q_rows = glyph(ord('"'))
    created[0x2018] = (rotate180(ap_rows), g_ap[:])
    created[0x2019] = (ap_rows, g_ap[:])
    created[0x201C] = (rotate180(q_rows), g_q[:])
    created[0x201D] = (q_rows, g_q[:])

    en_w = round(len(hy_rows[0]) * 1.35)
    for cp, new_w in ((0x2013, en_w), (0x2014, max(g_M[0], en_w + 2))):
        g = g_hy[:]
        g[2] = g_hy[2] + (new_w - len(hy_rows[0])) * 16
        created[cp] = (widen(hy_rows, new_w), g)
    minus = widen(hy_rows, g_P[0])
    g = g_P[:]
    g[4] = centered_top(len(minus))
    created[0x2212] = (minus, g)

    g = g_x[:]
    g[2] = g_P[2]
    g[4] = centered_top(len(x_rows))
    created[0x00D7] = (x_rows, g)

    s = max(4, g_P[1] * 2 // 3)
    rows = blank(s, s)
    stamp(rows, 0, 0, s, s)
    chamfer(rows, s)
    g = g_P[:]
    g[3] = g_P[3] + (g_P[0] - s) // 2
    g[4] = centered_top(s)
    created[0x2022] = (rows, g)

    outer = max(6, round(cap * 0.45))
    stroke = max(2, int(stem * 0.65 + 0.5))
    while outer - 2 * stroke < 2 and stroke > 1:
        stroke -= 1
    rows = blank(outer, outer)
    stamp(rows, 0, 0, outer, outer)
    for yy in range(stroke, outer - stroke):
        for xx in range(stroke, outer - stroke):
            rows[yy][xx] = False
    chamfer(rows, outer)
    created[0x00B0] = (rows, [outer, outer, (outer + 2) * 16, g_H[3], g_H[4], 0, 0])

    hc = max(7, round(g_x[1] * 0.85))
    hc += (hc + 1) % 2
    tc = max(2, int(stem * 0.8 + 0.5))
    half = hc // 2
    step = max(tc + 1, half + 1)
    gw = half + tc + step
    rows = blank(gw, hc + tc - 1)
    for k in range(2):
        pen_line(rows, k * step + half, 0, k * step, half, tc)
        pen_line(rows, k * step, half, k * step + half, 2 * half, tc)
    g = [gw, len(rows), (gw + 3) * 16, g_P[3], centered_top(len(rows)), 0, 0]
    created[0x00AB] = (rows, g)
    created[0x00BB] = (mirror_x(rows), g[:])

    # The left arrow mirrors the right one that extend_status_arrows.py draws, so both match.
    if index(0x2192) is not None:
        g, rows = glyph(0x2192)
        created[0x2190] = (mirror_x(rows), g)

    added = []
    for cp in sorted(created):
        if index(cp) is not None:
            continue
        rows, g = created[cp]
        w, h = len(rows[0]), len(rows)
        packed = bytearray((w * h + 7) // 8)
        for n, v in enumerate(v for row in rows for v in row):
            if v:
                packed[n // 8] |= 128 >> (n % 8)
        g = [w, h, g[2], g[3], g[4], len(packed), len(data)]
        data.extend(packed)
        metrics.append(g)
        entries.append((cp, cp, len(metrics) - 1))
        added.append(f"    {{{', '.join(map(str, g))}}},  // U+{cp:04X}\n")
    if not added:
        return

    source = source[:glyphs.end(1)] + "".join(added) + source[glyphs.end(1):]
    intervals = re.search(r"static const EpdUnicodeInterval " + name + r"Intervals\[\] = \{(.*?)\};", source, re.S)
    block = "\n" + "".join(f"    {{0x{a:X}, 0x{b:X}, 0x{i:X}}},\n" for a, b, i in sorted(entries))
    source = source[:intervals.start(1)] + block + source[intervals.end(1):]
    source = re.sub(r"(" + name + r"Intervals,\s*)\d+,", lambda m: m[1] + str(len(entries)) + ",", source)
    bitmap = re.search(r"static const uint8_t " + name + r"Bitmaps\[(\d+)\] = \{(.*?)\};", source, re.S)
    old = int(bitmap[1])
    tail = "".join("    " + ", ".join(f"0x{v:02X}" for v in data[i:i + 18]) + ",\n" for i in range(old, len(data), 18))
    block = f"static const uint8_t {name}Bitmaps[{len(data)}] = {{{bitmap[2]}{tail}}};"
    source = source[:bitmap.start()] + block + source[bitmap.end():]
    path.write_text(source, encoding="utf-8", newline="\n")
    print(name, "+", len(added), "glyphs,", len(data) - old, "bitmap bytes")


if __name__ == "__main__":
    for name in FONTS:
        extend(ROOT / "src/apps_local/ui/fonts" / (name + ".h"))
