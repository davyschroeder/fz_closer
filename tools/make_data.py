#!/usr/bin/env python3
"""Makes the data for Closer from tools/questions.py and the public-domain X11 misc-fixed pixel fonts.

Writes src/closer_data.h (for the Flipper app) and the DATA block in web/closer.js (for the browser version),
so both show the same cards with the same letters. Run it after changing a question.
"""
import gzip, json, os, re, sys
from PIL import PcfFontFile
sys.path.insert(0, os.path.dirname(__file__))
from questions import Q

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = {'small': '5x8', 'text': '6x10', 'title': '6x13B'}
CHARS = [chr(c) for c in range(32, 127)]

def load(name):
    p = '/usr/share/fonts/X11/misc/%s-ISO8859-1.pcf.gz' % name
    if not os.path.exists(p): p = '/usr/share/fonts/X11/misc/%s.pcf.gz' % name
    f = PcfFontFile.PcfFontFile(gzip.open(p))
    out = []
    for ch in CHARS:
        g = f.glyph[ord(ch)]
        (adv, _), (x0, y0, x1, y1), (bx0, by0, bx1, by1), im = g
        w, h = bx1 - bx0, by1 - by0
        rows = []
        for y in range(h):
            v = 0
            for x in range(w):
                if im.getpixel((x, y)): v |= 0x80 >> x
            rows.append(v)
        out.append(rows)
    return out, h, adv

def wrap(t, n):
    lines, cur = [], ''
    for w in t.split():
        if not cur: cur = w
        elif len(cur) + 1 + len(w) <= n: cur += ' ' + w
        else: lines.append(cur); cur = w
    lines.append(cur)
    return lines

def main():
    fonts = {k: load(v) for k, v in FONTS.items()}
    tw, th = fonts['text'][2], fonts['text'][1]
    per_line = 128 // tw
    for lvl, en, nl in Q:
        for t in (en, nl):
            if any(ord(c) < 32 or ord(c) > 126 for c in t): sys.exit('only plain ASCII please: ' + t)
            if len(wrap(t, per_line)) > 4: sys.exit('too long for 4 lines: ' + t)
    counts = [sum(1 for q in Q if q[0] == l) for l in (1, 2, 3)]

    # ---- C header ----
    h = ['/* Made by tools/make_data.py - do not edit by hand. */', '#pragma once', '#include <stdint.h>', '']
    for k, (rows, fh, adv) in fonts.items():
        flat = [v for r in rows for v in r]
        h.append('#define FONT_%s_W %d' % (k.upper(), adv))
        h.append('#define FONT_%s_H %d' % (k.upper(), fh))
        h.append('static const uint8_t font_%s[%d] = {%s};' % (k, len(flat), ','.join(str(v) for v in flat)))
    h.append('')
    h.append('#define CARD_COUNT %d' % len(Q))
    h.append('static const uint8_t card_level[CARD_COUNT] = {%s};' % ','.join(str(q[0]) for q in Q))
    for i, lang in ((1, 'en'), (2, 'nl')):
        h.append('static const char* const card_%s[CARD_COUNT] = {' % lang)
        h += ['    %s,' % json.dumps(q[i]) for q in Q]
        h.append('};')
    h.append('static const uint8_t level_count[3] = {%s};' % ','.join(map(str, counts)))
    open(os.path.join(ROOT, 'src', 'closer_data.h'), 'w').write('\n'.join(h) + '\n')

    # ---- JS data block ----
    data = {
        'fonts': {k: {'w': adv, 'h': fh, 'g': [''.join('%02x' % v for v in r) for r in rows]} for k, (rows, fh, adv) in fonts.items()},
        'level': [q[0] for q in Q], 'en': [q[1] for q in Q], 'nl': [q[2] for q in Q],
    }
    js_path = os.path.join(ROOT, 'web', 'closer.js')
    js = open(js_path).read()
    block = '/*DATA-BEGIN*/const DATA=%s;/*DATA-END*/' % json.dumps(data, separators=(',', ':'), ensure_ascii=True)
    js = re.sub(r'/\*DATA-BEGIN\*/.*?/\*DATA-END\*/', lambda m: block, js, flags=re.S)
    open(js_path, 'w').write(js)
    print('cards:', len(Q), 'per level:', counts, 'text font %dx%d, %d chars per line' % (tw, th, per_line))

if __name__ == '__main__':
    main()
