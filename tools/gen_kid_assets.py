#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The kid layer's fonts and pictures (firmware/src/kid.c) -> firmware/src/kid_assets.h, committed: a normal
build does not run this.

  tools/gen_kid_assets.py [OUT]        (needs Pillow with FreeType)

Everything is 4-bit alpha, two pixels a byte, high half first, each row from a whole byte:
  KF_TEXT, KF_SMALL   Nunito ExtraBold, ASCII
  KF_NOTE             Nunito Black, the big note letters A..G
  KF_SOLFA            Nunito Black, the letters of Do Re Mi Fa Sol La Ti
  KP_*                the clefs, the sharp (Noto Music), the note head, a picture per sound family
Fonts: assets/fonts/kid (SIL OFL 1.1).
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SRC = Path(__file__).resolve().parents[1]
FONTS = SRC / "assets" / "fonts" / "kid"
SS = 8                                       # pictures are drawn at 8x and scaled down


def pack(im):
    w, h = im.size
    px = im.load()
    out = bytearray()
    for y in range(h):
        for x in range(0, w, 2):
            a = (px[x, y] + 8) // 17
            b = (px[x + 1, y] + 8) // 17 if x + 1 < w else 0
            out.append(a << 4 | b)
    return out


def c_bytes(name, data):
    rows = ["    " + ",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32)]
    return [f"static const uint8_t {name}[{len(data)}] = {{", *rows, "};"]


def font(name, file, size, chars):
    """glyphs cropped to their ink; y0 is counted from the top of the tallest glyph of the set"""
    f = ImageFont.truetype(str(FONTS / file), size)
    boxes = {c: f.getbbox(c) for c in chars}
    top = min(b[1] for c, b in boxes.items() if c != " ")
    bot = max(b[3] for c, b in boxes.items() if c != " ")
    glyphs, data = [], bytearray()
    for c in chars:
        pad = 4
        w = int(f.getlength(c) + 0.999) + 2 * pad
        im = Image.new("L", (w, bot - top), 0)
        ImageDraw.Draw(im).text((pad, -top), c, font=f, fill=255)
        ink = im.getbbox() or (pad, 0, pad, 0)
        g = im.crop(ink)
        glyphs.append((ord(c), len(data), g.width, g.height, ink[0] - pad, ink[1], int(f.getlength(c) + 0.5)))
        data += pack(g)
    out = c_bytes(name + "_PX", data)
    out.append(f"static const kid_glyph_t {name}_G[{len(glyphs)}] = {{")
    out += [f"    {{{c}, {off}, {w}, {h}, {x}, {y}, {adv}}}," for c, off, w, h, x, y, adv in glyphs]
    out += ["};", f"static const kid_font_t {name} = {{{bot - top}, {len(glyphs)}, {name}_G, {name}_PX}};", ""]
    return out, len(data) + 8 * len(glyphs)


def pic(name, im):
    data = pack(im)
    return c_bytes(name + "_PX", data) + [f"static const kid_pic_t {name} = {{{im.width}, {im.height}, {name}_PX}};", ""], len(data)


def music(ch, height):
    """a sign of Noto Music, its ink scaled to `height` pixels"""
    f = ImageFont.truetype(str(FONTS / "noto-music-music-400-normal.woff"), 400)
    im = Image.new("L", (900, 1200), 0)
    ImageDraw.Draw(im).text((200, 200), ch, font=f, fill=255)
    im = im.crop(im.getbbox())
    return im.resize((max(1, round(im.width * height / im.height)), height), Image.LANCZOS)


def drawn(w, h, fn):
    im = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(im)

    def s(*v):
        return [a * SS for a in v]
    fn(d, s, im)
    return im.resize((w, h), Image.LANCZOS)


def head(d, s, im):                          # the note head: a tilted ellipse
    e = Image.new("L", im.size, 0)
    ImageDraw.Draw(e).ellipse(s(1.2, 2.2, 17.8, 13.8), fill=255)
    im.paste(e.rotate(20, Image.BICUBIC), (0, 0))


# ---- the families' pictures, 30 x 26, white on the family's colour
def p_piano(d, s, im):
    d.rounded_rectangle(s(1, 2, 29, 24), 2 * SS, fill=255)
    for x in (6, 11.2, 18.6, 23.8):
        d.rectangle(s(x - 1.6, 2, x + 1.6, 15), fill=0)
    for x in (8.6, 15, 21.4):
        d.rectangle(s(x - 0.4, 15, x + 0.4, 24), fill=0)
    d.rectangle(s(14.6, 2, 15.4, 24), fill=0)


def p_keys(d, s, im):                        # a little synth: three knobs over its keys
    d.rounded_rectangle(s(1, 3, 29, 23), 3 * SS, fill=255)
    for x in (6.5, 12.5, 18.5):
        d.ellipse(s(x - 2, 5.5, x + 2, 9.5), fill=0)
    d.rectangle(s(22, 6, 26.5, 9), fill=0)
    d.rectangle(s(4, 12, 26, 20.5), fill=0)
    for i in range(6):
        d.rectangle(s(4.6 + i * 3.6, 12.6, 7.4 + i * 3.6, 20), fill=255)


def p_bells(d, s, im):
    d.ellipse(s(13, 1, 17, 5), fill=255)
    d.pieslice(s(7, 3, 23, 21), 180, 360, fill=255)
    d.polygon(s(7, 12, 23, 12, 26.5, 20, 3.5, 20), fill=255)
    d.ellipse(s(12, 19.5, 18, 25.5), fill=255)
    d.rectangle(s(3, 19.6, 27, 20.6), fill=0)


def p_strings(d, s, im):                     # a violin
    v = Image.new("L", im.size, 0)
    q = ImageDraw.Draw(v)
    q.rectangle(s(14, 0, 16, 14), fill=255)
    q.rectangle(s(12.4, 0.4, 17.6, 2.6), fill=255)
    q.ellipse(s(10.2, 7.5, 19.8, 16.5), fill=255)
    q.ellipse(s(8.8, 13, 21.2, 25.5), fill=255)
    q.rectangle(s(14.6, 8, 15.4, 20), fill=0)
    q.rectangle(s(12.4, 19.6, 17.6, 20.8), fill=0)
    im.paste(v.rotate(-32, Image.BICUBIC), (0, 0))


def p_winds(d, s, im):                       # a trumpet
    d.polygon(s(19, 9.6, 28.6, 3, 28.6, 20, 19, 13.4), fill=255)
    d.rectangle(s(2, 10, 20, 13), fill=255)
    d.rectangle(s(0.8, 8.6, 2.6, 14.4), fill=255)
    d.rounded_rectangle(s(7, 11, 19, 20.5), 4 * SS, outline=255, width=int(2.6 * SS))
    for x in (9.5, 13, 16.5):
        d.rectangle(s(x - 1, 5, x + 1, 11), fill=255)
        d.rectangle(s(x - 1.7, 4, x + 1.7, 5.6), fill=255)


def p_bass(d, s, im):                        # a loudspeaker
    d.rounded_rectangle(s(6, 0.6, 24, 25.4), 3 * SS, fill=255)
    d.ellipse(s(8.4, 9.4, 21.6, 22.6), fill=0)
    d.ellipse(s(10.6, 11.6, 19.4, 20.4), fill=255)
    d.ellipse(s(13.2, 14.2, 16.8, 17.8), fill=0)
    d.ellipse(s(12.8, 3, 17.2, 7.4), fill=0)


def p_leads(d, s, im):                       # a star
    import math
    pts = []
    for i in range(10):
        r = 13.5 if i % 2 == 0 else 6
        a = math.pi * (i / 5 - 0.5)
        pts += [(15 + r * math.cos(a)) * SS, (14.3 + r * math.sin(a)) * SS]
    d.polygon(pts, fill=255)


def p_space(d, s, im):                       # a planet and its ring
    ring = Image.new("L", im.size, 0)
    q = ImageDraw.Draw(ring)
    q.ellipse(s(0.5, 8.6, 29.5, 17.4), outline=255, width=int(2.2 * SS))
    d.ellipse(s(7, 5, 23, 21), fill=255)
    cut = Image.new("L", im.size, 0)
    ImageDraw.Draw(cut).ellipse(s(-1, 7.2, 31, 18.8), outline=255, width=int(5 * SS))
    ImageDraw.Draw(cut).rectangle(s(0, 0, 30, 12.5), fill=0)
    im.paste(0, (0, 0), cut)
    top = ring.copy()
    ImageDraw.Draw(top).pieslice(s(7, 5, 23, 21), 180, 360, fill=0)
    im.paste(255, (0, 0), top)
    im.paste(im.rotate(18, Image.BICUBIC), (0, 0))


def main(out):
    L = ["/* generated by tools/gen_kid_assets.py: the kid layer's fonts and pictures, 4-bit alpha.",
         " * Letters: Nunito (The Nunito Project Authors); clefs, sharp: Noto Music (The Noto Project Authors), both SIL",
         " * OFL 1.1 (assets/fonts/kid) */", "#pragma once", "#include <stdint.h>",
         "typedef struct { uint8_t ch; uint16_t off; uint8_t w, h; int8_t x, y; uint8_t adv; } kid_glyph_t;",
         "typedef struct { uint8_t h, n; const kid_glyph_t *g; const uint8_t *px; } kid_font_t;",
         "typedef struct { uint8_t w, h; const uint8_t *px; } kid_pic_t;", ""]
    ascii_ = "".join(map(chr, range(32, 127)))
    total = 0
    parts = [font("KF_TEXT", "nunito-latin-800-normal.woff", 18, ascii_),
             font("KF_SMALL", "nunito-latin-800-normal.woff", 14, ascii_),
             font("KF_NOTE", "nunito-latin-900-normal.woff", 76, "ABCDEFG"),
             font("KF_SOLFA", "nunito-latin-900-normal.woff", 48, "DFLMRSTaeilo"),
             pic("KP_TREBLE", music("\U0001d11e", 92)), pic("KP_BASS", music("\U0001d122", 42)),
             pic("KP_SHARP", music("\u266f", 26)), pic("KP_SHARP_S", music("\u266f", 32)),
             pic("KP_HEAD", drawn(19, 16, head))]
    names = ("PIANO", "KEYS", "BELLS", "STRINGS", "WINDS", "BASS", "LEADS", "SPACE")
    parts += [pic("KP_F_" + n, drawn(30, 26, globals()["p_" + n.lower()])) for n in names]
    for lines, n in parts:
        L += lines
        total += n
    Path(out).write_text("\n".join(L) + "\n")
    print(f"kid assets: {total} B -> {out}")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else SRC / "firmware" / "src" / "kid_assets.h")
