#!/usr/bin/env python3
"""Write device.svg: an original vector drawing of the OP-1 Field's top panel.

Run:  python3 -I make_device.py            (from anywhere)

Units are millimetres. The layout comes from measurements of TE's top-down
product photo (proportions only; nothing of the photo is embedded or traced):
17 x 6 key grid, pitch 15.67 mm, origin at (4.53, 4.50) on a 288 x 103.2 body.

The key legends use TE's own font and icon glyphs, read from the owner's unit
file unit/display/op_font_34.svg (private, local page). The glyphs used are
cached in te_glyphs.json beside this script, so the drawing can be rebuilt
without the unit folder. Legends with no matching glyph are drawn here, in the
same stroke weight; each is marked "drawn" in LEGENDS below.

Interactive elements carry class "ctl" and data-name (keys, by keymap.json
name) or data-knob (encoders 0..3). The screen area is <rect id="screen-area">;
the page puts its 480x216 canvas exactly over it.
"""
import json
import math
import os
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_SVG = os.path.normpath(os.path.join(HERE, '..', '..', 'unit', 'display', 'op_font_34.svg'))
GLYPH_CACHE = os.path.join(HERE, 'te_glyphs.json')
OUT = os.path.join(HERE, 'device.svg')

# ---------------------------------------------------------------- geometry
BODY_W, BODY_H = 288.0, 103.2
VB = (0.0, 0.0, 291.6, 103.2)          # includes the power switch tab on the right edge
P = 15.67                               # key pitch
GX, GY = 4.53, 4.50                     # top-left of the key grid
GAP = 0.46                              # dark gap between caps
CAP_R = 0.55                            # cap corner radius
BOSS_R = 5.0                            # raised round button on a key (0.64 P)
INK = '#3a3e44'                         # legend colour
REC_RED = '#f0481a'
SW = 0.19                               # legend stroke width (mm)

def cell(col, row, w=1.0, h=1.0):
    """Centre and size of a cap covering w x h cells from (col,row)."""
    x0 = GX + col * P + GAP / 2
    y0 = GY + row * P + GAP / 2
    cw = w * P - GAP
    ch = h * P - GAP
    return x0 + cw / 2, y0 + ch / 2, cw, ch

def f(v):
    s = ('%.3f' % v).rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s

# ---------------------------------------------------------------- TE glyphs
# name -> (svg id, bbox in font units [x0,y0,x1,y1], optional x-min filter)
GLYPHS = {
    '1': ('_x31_', [60, 85, 60, 105]), '2': ('_x32_', [65, 85, 81.14, 105]),
    '3': ('_x33_', [85, 85, 101, 105]), '4': ('_x34_', [105, 85, 121.5, 105]),
    '5': ('_x35_', [125, 85, 141, 105]), '6': ('_x36_', [145, 85, 161, 105]),
    '7': ('_x37_', [165, 85, 181, 105]), '8': ('_x38_', [185, 85, 201, 105]),
    # the font's letter groups are named in lower case; their shapes are capitals
    'C': ('c', [85, 35, 99.88, 55]), 'I': ('i', [210, 35, 210, 55]),
    'M': ('m', [275, 35, 291, 55]), 'N': ('n', [295, 35, 309, 55]),
    'O': ('o', [315, 35, 330, 55]), 'P': ('p', [40, 60, 55, 80]),
    'T': ('t', [120, 60, 135, 80]), 'U': ('u', [140, 60, 155, 80]),
    '-': ('_x2D__1_', [60, 120, 75, 120]),
    'synth': ('S', [264.11, 135, 304.9, 155]),
    'drum': ('D', [309.11, 135, 329.11, 155]),
    'tape': ('T', [35.69, 186.89, 81.37, 206.89]),
    'mixer': ('M', [140, 187.5, 157.7, 207.5]),
    'seq': ('Q', [90.69, 188.25, 122.92, 203.25]),
    'loop': ('LOOP', [312.5, 161.5, 337.5, 175]),
    'play': ('P', [62.5, 160.13, 80, 179.87]),
    'stop': ('STOP', [113, 160.5, 132, 179.5]),
    'ring': ('DOT', [333.75, 140.24, 343.75, 150.24]),
    'rev_r': ('PLAY_x5F_REV_1_', [366, 160, 381, 180], 362.0),
}
DRAW_TAGS = {'path', 'line', 'polyline', 'polygon', 'circle', 'rect', 'ellipse'}
SVGNS = '{http://www.w3.org/2000/svg}'

def _first_x(el):
    tag = el.tag.replace(SVGNS, '')
    import re
    if tag == 'path':
        m = re.search(r'[Mm]\s*(-?[\d.]+)', el.get('d', ''))
        return float(m.group(1)) if m else 0
    if tag in ('polyline', 'polygon'):
        return float(el.get('points', '0').replace(',', ' ').split()[0])
    if tag == 'line':
        return float(el.get('x1', 0))
    if tag in ('circle', 'ellipse'):
        return float(el.get('cx', 0))
    return float(el.get('x', 0))

def extract_glyphs(path):
    tree = ET.parse(path)
    by_id = {el.get('id'): el for el in tree.iter() if el.get('id')}
    out = {}
    for name, spec in GLYPHS.items():
        gid, bbox = spec[0], spec[1]
        xmin = spec[2] if len(spec) > 2 else None
        root = by_id.get(gid)
        if root is None:
            raise SystemExit('glyph %s (%s) not found in %s' % (name, gid, path))
        els = [root] if root.tag.replace(SVGNS, '') in DRAW_TAGS else \
              [e for e in root.iter() if e.tag.replace(SVGNS, '') in DRAW_TAGS]
        parts = []
        for e in els:
            tag = e.tag.replace(SVGNS, '')
            stroke = (e.get('stroke') or 'none').upper()
            fill = (e.get('fill') or '#000000').upper()
            if stroke == '#FFFF00':
                continue                      # Illustrator frame, not ink
            if xmin is not None and _first_x(e) < xmin:
                continue
            attrs = {}
            for k, v in e.attrib.items():
                if k in ('id', 'fill', 'stroke', 'stroke-width', 'stroke-linecap', 'stroke-miterlimit'):
                    continue
                attrs[k] = ' '.join(v.split())
            if fill != 'NONE' and stroke not in ('NONE', '#000000'):
                stroke = 'NONE'               # light "knockout" outline around a dot: drop it
            kind = 'fill' if fill != 'NONE' and stroke == 'NONE' else 'stroke'
            if kind == 'stroke' and fill != 'NONE':
                kind = 'both'
            sw = float(e.get('stroke-width', '1')) if kind != 'fill' else 0
            parts.append({'tag': tag, 'attrs': attrs, 'kind': kind, 'sw': sw})
        out[name] = {'bbox': bbox, 'parts': parts}
    return out

def load_glyphs():
    if os.path.exists(FONT_SVG):
        g = extract_glyphs(FONT_SVG)
        with open(GLYPH_CACHE, 'w') as fh:
            json.dump({'source': 'unit/display/op_font_34.svg (the owner\'s unit)', 'glyphs': g}, fh, indent=0)
        return g
    if os.path.exists(GLYPH_CACHE):
        return json.load(open(GLYPH_CACHE))['glyphs']
    raise SystemExit('need %s or %s' % (FONT_SVG, GLYPH_CACHE))

G = None

def glyph(name, cx, cy, height=None, scale=None, sw=SW, color=INK, anchor='c'):
    """Place TE glyph `name` with its box centred on (cx, cy)."""
    g = G[name]
    x0, y0, x1, y1 = g['bbox']
    s = scale if scale is not None else height / (y1 - y0)
    if anchor == 'c':
        tx = cx - (x0 + x1) / 2 * s
    else:                                     # 'l': left edge at cx
        tx = cx - x0 * s
    ty = cy - (y0 + y1) / 2 * s
    out = ['<g transform="translate(%s %s) scale(%s)">' % (f(tx), f(ty), f(s))]
    for p in g['parts']:
        a = ' '.join('%s="%s"' % (k, v) for k, v in p['attrs'].items())
        if p['kind'] == 'fill':
            out.append('<%s %s fill="%s"/>' % (p['tag'], a, color))
        else:
            fill = color if p['kind'] == 'both' else 'none'
            out.append('<%s %s fill="%s" stroke="%s" stroke-width="%s" stroke-linecap="square"/>'
                       % (p['tag'], a, fill, color, f(sw / s)))
    out.append('</g>')
    return ''.join(out)

def glyph_width(name, s):
    x0, _, x1, _ = G[name]['bbox']
    return (x1 - x0) * s

def te_text(text, cx, cy, height, sw=SW, color=INK, gap=None):
    """A word in TE's capitals, centred on (cx, cy). height: cap height in mm."""
    s = height / 20.0
    gap = 5 * s if gap is None else gap
    widths = [glyph_width(ch, s) for ch in text]
    total = sum(widths) + gap * (len(text) - 1)
    x = cx - total / 2
    out = []
    for ch, w in zip(text, widths):
        out.append(glyph(ch, x + w / 2, cy, scale=s, sw=sw, color=color))
        x += w + gap
    return ''.join(out)

# ---------------------------------------------------------------- drawn legends
# Lower-case letters for "shift" and "field" (TE's font has capitals only), drawn
# here on a 20-unit cap height with round geometric bowls. (drawn)
LOWER = {
    's': (9.6, 'M8.9 9.3C8.3 7.9 6.9 7 4.9 7C2.5 7 1 8.3 1 10C1 11.8 2.6 12.7 4.9 13.1C7.3 13.6 9.1 14.5 9.1 16.7C9.1 18.8 7.4 20 5 20C2.7 20 1.1 19 0.5 17.4'),
    'h': (9.5, 'M0 0V20M0 12.2C0 9.1 2.1 7 4.75 7C7.4 7 9.5 9.1 9.5 12.2V20'),
    'i': (0.0, 'M0 7V20M0 1.6V2.2'),
    'f': (6.0, 'M6 0.6C5.5 0.2 4.9 0 4.1 0C2.4 0 1.6 1.1 1.6 3V20M-1 7.4H5.6'),
    't': (6.0, 'M1.8 1.8V16.8C1.8 19 2.9 20 4.7 20H6M-0.6 7.4H5.8'),
    'e': (10.0, 'M0.6 13.4H10C10 9.6 8.1 7 5.3 7C2.4 7 0.5 9.6 0.5 13.5C0.5 17.4 2.4 20 5.3 20C7.4 20 8.9 19 9.7 17.3'),
    'l': (0.0, 'M0 0V20'),
    'd': (9.5, 'M9.5 0V20M9.5 13.5C9.5 9.6 7.6 7 4.75 7C1.9 7 0 9.6 0 13.5C0 17.4 1.9 20 4.75 20C7.6 20 9.5 17.4 9.5 13.5'),
}

def lower_text(text, cx, cy, height, sw=SW, color=INK, gap=3.6):
    """height: ascender height (20 units). Centred on the x-height band + ascenders."""
    s = height / 20.0
    widths = [LOWER[c][0] for c in text]
    total = sum(widths) + gap * (len(text) - 1)
    x = -total / 2
    out = ['<g transform="translate(%s %s) scale(%s)" fill="none" stroke="%s" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round">'
           % (f(cx), f(cy - 10 * s), f(s), color, f(sw / s))]
    for c, w in zip(text, widths):
        out.append('<path transform="translate(%s 0)" d="%s"/>' % (f(x), LOWER[c][1]))
        x += w + gap
    out.append('</g>')
    return ''.join(out)

def stroke_g(inner, cx, cy, sw=SW, color=INK, cap='round'):
    return ('<g transform="translate(%s %s)" fill="none" stroke="%s" stroke-width="%s" stroke-linecap="%s" stroke-linejoin="round">%s</g>'
            % (f(cx), f(cy), color, f(sw), cap, inner))

def icon_help(cx, cy):          # speech bubble (drawn)
    return stroke_g('<rect x="-2.17" y="-1.4" width="4.34" height="2.6" rx="1.3"/><path d="M0 1.2V2.25"/>', cx, cy - 0.35)

def icon_metronome(cx, cy):     # metronome (drawn)
    return stroke_g('<path d="M-0.55 -1.75H0.45L1.55 1.75H-1.55Z"/><path d="M-0.55 1.05L1.15 -1.05"/>'
                    '<circle cx="1.3" cy="-1.2" r="0.36" fill="%s" stroke="none"/>' % INK, cx - 0.05, cy + 0.05)

def icon_lift(cx, cy):          # arrow up over a base line (drawn)
    return stroke_g('<path d="M0 0.95V-1.75M-1.05 -0.7L0 -1.75L1.05 -0.7M-1.5 1.75H1.5"/>', cx, cy)

def icon_drop(cx, cy):          # arrow down onto a base line (drawn)
    return stroke_g('<path d="M0 -1.9V0.75M-1.05 -0.3L0 0.75L1.05 -0.3M-1.5 1.65H1.5"/>', cx, cy)

def icon_split(cx, cy):         # scissors (drawn)
    return stroke_g('<circle cx="-1.45" cy="-0.95" r="0.62"/><circle cx="-1.45" cy="0.95" r="0.62"/>'
                    '<path d="M-0.92 -0.62L2.45 1.45M-0.92 0.62L2.45 -1.45"/>', cx + 0.35, cy + 0.08)

def icon_arrow(cx, cy, direction):   # octave arrows (drawn)
    d = 'M1.65 0H-1.65M-0.55 -1.1L-1.65 0L-0.55 1.1' if direction < 0 else 'M-1.65 0H1.65M0.55 -1.1L1.65 0L0.55 1.1'
    return stroke_g('<path d="%s"/>' % d, cx, cy)

def icon_mic(cx, cy):           # the input key's needle (drawn)
    return stroke_g('<path d="M-1.35 1.35L0.75 -0.75"/><circle cx="0.95" cy="-0.95" r="0.55" fill="%s" stroke="none"/>' % REC_RED,
                    cx, cy, sw=0.26, color=REC_RED)

def tape_rec_arc(cx, cy):       # the arc beside sound key 4's tape icon (drawn)
    return stroke_g('<path d="M0 -0.95A1.3 1.3 0 0 1 0.15 0.95"/>', cx, cy, sw=0.15)

def four_dots(cx, cy):          # sound key 6 (drawn)
    return ''.join('<circle cx="%s" cy="%s" r="0.21" fill="%s"/>' % (f(cx + (i - 1.5) * 0.97), f(cy), INK) for i in range(4))

def rec_dot(cx, cy):
    return ('<circle cx="%s" cy="%s" r="1.32" fill="%s"/>' % (f(cx), f(cy), REC_RED) +
            '<circle cx="%s" cy="%s" r="1.32" fill="url(#gRecShine)"/>' % (f(cx), f(cy)))

# Sizes measured on TE's top-down photo (mm, relative to the key centre).
DIG = 2.68      # sound-key digits
SUB = 1.52      # sound-key second legends

def legend(name, cx, cy):
    L = {
        'help': lambda: icon_help(cx, cy),
        'metronome': lambda: icon_metronome(cx, cy),
        'synth': lambda: glyph('synth', cx, cy + 0.07, scale=5.53 / 40.79),
        'drum': lambda: glyph('drum', cx, cy + 0.07, scale=3.14 / 20.0) +
                        stroke_g('<path d="M0 1.5V2.2"/>', cx, cy + 0.07, cap='square'),
        'tape': lambda: glyph('tape', cx, cy + 0.03, scale=4.95 / 45.68),
        'mixer': lambda: glyph('mixer', cx, cy - 0.26, scale=2.64 / 20.0, sw=0.21),
        't1': lambda: glyph('1', cx, cy + 0.03, height=5.2),
        't2': lambda: glyph('2', cx, cy + 0.03, height=5.2),
        't3': lambda: glyph('3', cx, cy + 0.03, height=5.2),
        't4': lambda: glyph('4', cx, cy + 0.03, height=5.2),
        's1': lambda: glyph('1', cx, cy - 1.4, height=DIG) + te_text('IN', cx, cy + 1.95, SUB, sw=0.16),
        's2': lambda: glyph('2', cx, cy - 1.4, height=DIG) + te_text('OUT', cx, cy + 1.95, SUB, sw=0.16),
        's3': lambda: glyph('3', cx, cy - 1.4, height=DIG) + glyph('loop', cx, cy + 2.0, scale=0.105, sw=0.17),
        's4': lambda: glyph('4', cx, cy - 1.4, height=DIG) + glyph('tape', cx - 0.25, cy + 1.95, scale=0.083, sw=0.16)
                      + tape_rec_arc(cx + 1.75, cy + 1.75),
        's5': lambda: glyph('5', cx, cy - 1.4, height=DIG) + glyph('rev_r', cx, cy + 1.95, height=SUB, sw=0.16),
        's6': lambda: glyph('6', cx, cy - 1.4, height=DIG) + four_dots(cx, cy + 2.05),
        's7': lambda: glyph('7', cx, cy - 1.4, height=DIG) + te_text('M1', cx, cy + 1.95, SUB, sw=0.16),
        's8': lambda: glyph('8', cx, cy - 1.4, height=DIG) + te_text('M2', cx, cy + 1.95, SUB, sw=0.16),
        'seq': lambda: glyph('seq', cx, cy - 0.22, scale=4.46 / 32.23),
        'lift': lambda: icon_lift(cx, cy),
        'drop': lambda: icon_drop(cx, cy),
        'split': lambda: icon_split(cx, cy),
        'rec': lambda: rec_dot(cx, cy),
        'play': lambda: glyph('play', cx + 0.35, cy + 0.05, scale=0.13),
        'stop': lambda: glyph('stop', cx + 0.07, cy + 0.01, scale=0.115),
        'oct_down': lambda: icon_arrow(cx, cy, -1),
        'oct_up': lambda: icon_arrow(cx, cy, 1),
        'shift': lambda: lower_text('shift', cx, cy - 0.15, 2.4, sw=0.2),
        'mic': lambda: icon_mic(cx, cy),
        'com': lambda: glyph('ring', cx, cy - 1.8, scale=0.24, sw=0.17) +
                       '<circle cx="%s" cy="%s" r="0.33" fill="%s"/>' % (f(cx), f(cy - 1.8), INK) +
                       te_text('COM', cx, cy + 1.55, 2.0, sw=0.17),
    }
    return L[name]() if name in L else ''

# ---------------------------------------------------------------- parts
def defs():
    return '''<defs>
  <linearGradient id="gAlu" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#dcdcdb"/><stop offset=".55" stop-color="#cfcfce"/><stop offset="1" stop-color="#bdbdbc"/>
  </linearGradient>
  <linearGradient id="gAluSide" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#fff" stop-opacity=".12"/><stop offset=".4" stop-color="#fff" stop-opacity="0"/>
    <stop offset=".75" stop-color="#000" stop-opacity=".03"/><stop offset=".94" stop-color="#000" stop-opacity=".10"/>
    <stop offset="1" stop-color="#000" stop-opacity=".16"/>
  </linearGradient>
  <linearGradient id="gAluEdge" x1="0" y1="0" x2=".25" y2="1">
    <stop offset="0" stop-color="#fbfbfb"/><stop offset=".5" stop-color="#e2e2e1"/><stop offset="1" stop-color="#8c8c8b"/>
  </linearGradient>
  <pattern id="pGrain" patternUnits="userSpaceOnUse" width="22" height="22">
    <image id="grainImg" width="22" height="22" href="" preserveAspectRatio="none"/>
  </pattern>
  <radialGradient id="gLight" cx=".22" cy="-.1" r="1.25" gradientTransform="translate(0 0) scale(1 2.8)" >
    <stop offset="0" stop-color="#fff" stop-opacity=".07"/><stop offset=".45" stop-color="#fff" stop-opacity="0"/>
    <stop offset=".8" stop-color="#2a221e" stop-opacity=".035"/><stop offset="1" stop-color="#2a221e" stop-opacity=".07"/>
  </radialGradient>
  <linearGradient id="gCap" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#ebe8e6"/><stop offset=".55" stop-color="#e2dfdd"/><stop offset="1" stop-color="#d8d4d2"/>
  </linearGradient>
  <linearGradient id="gCapEdge" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#fff" stop-opacity=".95"/><stop offset=".10" stop-color="#fff" stop-opacity=".15"/>
    <stop offset=".85" stop-color="#5a4f4a" stop-opacity="0"/><stop offset="1" stop-color="#5a4f4a" stop-opacity=".38"/>
  </linearGradient>
  <linearGradient id="gCapSide" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#fff" stop-opacity=".55"/><stop offset=".06" stop-color="#fff" stop-opacity="0"/>
    <stop offset=".94" stop-color="#5a4f4a" stop-opacity="0"/><stop offset="1" stop-color="#5a4f4a" stop-opacity=".18"/>
  </linearGradient>
  <radialGradient id="gBossShadow" cx=".5" cy=".5" r=".5">
    <stop offset="0" stop-color="#5f5550" stop-opacity=".50"/><stop offset=".58" stop-color="#5f5550" stop-opacity=".38"/>
    <stop offset=".76" stop-color="#5f5550" stop-opacity=".15"/><stop offset="1" stop-color="#5f5550" stop-opacity="0"/>
  </radialGradient>
  <radialGradient id="gBossHalo" cx=".5" cy=".5" r=".5">
    <stop offset="0" stop-color="#fff" stop-opacity=".75"/><stop offset=".66" stop-color="#fff" stop-opacity=".55"/>
    <stop offset="1" stop-color="#fff" stop-opacity="0"/>
  </radialGradient>
  <radialGradient id="gBossFace" cx=".46" cy=".36" r=".7">
    <stop offset="0" stop-color="#ebe8e6"/><stop offset=".6" stop-color="#e4e1df"/><stop offset="1" stop-color="#d9d5d3"/>
  </radialGradient>
  <linearGradient id="gBossRim" x1="0" y1="0" x2=".12" y2="1">
    <stop offset="0" stop-color="#fff" stop-opacity=".7"/><stop offset=".3" stop-color="#fff" stop-opacity=".1"/>
    <stop offset=".6" stop-color="#5a4f4a" stop-opacity="0"/><stop offset="1" stop-color="#5a4f4a" stop-opacity=".30"/>
  </linearGradient>
  <linearGradient id="gPillFace" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#ebe8e6"/><stop offset=".5" stop-color="#e3e0de"/><stop offset="1" stop-color="#dad6d4"/>
  </linearGradient>
  <linearGradient id="gPillRim" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#fff" stop-opacity=".95"/><stop offset=".08" stop-color="#fff" stop-opacity=".1"/>
    <stop offset=".9" stop-color="#5a4f4a" stop-opacity="0"/><stop offset="1" stop-color="#5a4f4a" stop-opacity=".34"/>
  </linearGradient>
  <linearGradient id="gPillSide" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#fff" stop-opacity=".6"/><stop offset=".2" stop-color="#fff" stop-opacity="0"/>
    <stop offset=".8" stop-color="#5a4f4a" stop-opacity="0"/><stop offset="1" stop-color="#5a4f4a" stop-opacity=".16"/>
  </linearGradient>
  <filter id="fSoft" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation=".75"/></filter>
  <filter id="fSofter" x="-40%" y="-40%" width="180%" height="180%"><feGaussianBlur stdDeviation="1.1"/></filter>
  <radialGradient id="gBlack" cx=".42" cy=".34" r=".72">
    <stop offset="0" stop-color="#2e2e30"/><stop offset=".55" stop-color="#18181a"/><stop offset="1" stop-color="#0c0c0d"/>
  </radialGradient>
  <linearGradient id="gBlackRim" x1="0" y1="0" x2=".1" y2="1">
    <stop offset="0" stop-color="#fff" stop-opacity=".22"/><stop offset=".3" stop-color="#fff" stop-opacity="0"/>
    <stop offset="1" stop-color="#000" stop-opacity=".5"/>
  </linearGradient>
  <radialGradient id="gRecShine" cx=".38" cy=".3" r=".75">
    <stop offset="0" stop-color="#fff" stop-opacity=".22"/><stop offset=".5" stop-color="#fff" stop-opacity="0"/>
    <stop offset="1" stop-color="#7a1a00" stop-opacity=".25"/>
  </radialGradient>
  <radialGradient id="gHole" cx=".5" cy=".42" r=".6">
    <stop offset="0" stop-color="#0d0d0e"/><stop offset=".7" stop-color="#202022"/><stop offset="1" stop-color="#55524f"/>
  </radialGradient>
  <linearGradient id="gGlassRim" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#5a5c60"/><stop offset=".5" stop-color="#232427"/><stop offset="1" stop-color="#3a3b3e"/>
  </linearGradient>
  <linearGradient id="gGlass" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#121315"/><stop offset="1" stop-color="#09090a"/>
  </linearGradient>
  <radialGradient id="gKnobShadow" cx=".5" cy=".5" r=".5">
    <stop offset="0" stop-color="#4d4440" stop-opacity=".55"/><stop offset=".58" stop-color="#4d4440" stop-opacity=".38"/>
    <stop offset=".8" stop-color="#4d4440" stop-opacity=".12"/><stop offset="1" stop-color="#4d4440" stop-opacity="0"/>
  </radialGradient>
  <radialGradient id="gCollar" cx=".45" cy=".38" r=".66">
    <stop offset="0" stop-color="#f5f2f0"/><stop offset=".62" stop-color="#ebe7e5"/><stop offset=".86" stop-color="#dcd7d5"/>
    <stop offset="1" stop-color="#c9c3c0"/>
  </radialGradient>
  <linearGradient id="gCollarRim" x1="0" y1="0" x2=".15" y2="1">
    <stop offset="0" stop-color="#fff" stop-opacity=".9"/><stop offset=".4" stop-color="#fff" stop-opacity="0"/>
    <stop offset=".7" stop-color="#4d4440" stop-opacity="0"/><stop offset="1" stop-color="#4d4440" stop-opacity=".45"/>
  </linearGradient>
  <radialGradient id="gSpec" cx=".5" cy=".5" r=".5">
    <stop offset="0" stop-color="#fff" stop-opacity=".55"/><stop offset="1" stop-color="#fff" stop-opacity="0"/>
  </radialGradient>
  <linearGradient id="gPressShade" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#2a221e" stop-opacity=".30"/><stop offset=".14" stop-color="#2a221e" stop-opacity=".12"/>
    <stop offset="1" stop-color="#2a221e" stop-opacity=".08"/>
  </linearGradient>
  <linearGradient id="gTab" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#9c9c9b"/><stop offset=".35" stop-color="#d6d6d5"/><stop offset="1" stop-color="#a9a9a8"/>
  </linearGradient>
  @KNOBS@
</defs>'''.replace('@KNOBS@', knob_gradients())

KNOBS = [  # the Field's encoder, cap colour (from TE's photo of the Field)
    ('blue', '#1f2540'),
    ('ochre', '#a27b52'),     # the second encoder (the original OP-1's green; the Field has no green knob)
    ('grey', '#8a898b'),      # the third encoder (the original OP-1's white; the Field has no white knob)
    ('orange', '#e2522a'),
]

def mix(c, other, t):
    a = [int(c[i:i + 2], 16) for i in (1, 3, 5)]
    b = [int(other[i:i + 2], 16) for i in (1, 3, 5)]
    return '#%02x%02x%02x' % tuple(round(x + (y - x) * t) for x, y in zip(a, b))

def knob_gradients():
    out = []
    for i, (_, c) in enumerate(KNOBS):
        out.append('<radialGradient id="gKnob%d" cx=".44" cy=".36" r=".72">'
                   '<stop offset="0" stop-color="%s"/><stop offset=".7" stop-color="%s"/>'
                   '<stop offset=".93" stop-color="%s"/><stop offset="1" stop-color="%s"/></radialGradient>'
                   % (i, mix(c, '#ffffff', .07), c, mix(c, '#000000', .10), mix(c, '#000000', .30)))
    return '\n  '.join(out)

def cap_rect(cw, ch, extra_cls=''):
    x, y = -cw / 2, -ch / 2
    return ('<rect class="cap%s" x="%s" y="%s" width="%s" height="%s" rx="%s" fill="url(#gCap)"/>'
            '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="none" stroke="url(#gCapEdge)" stroke-width=".26"/>'
            '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="none" stroke="url(#gCapSide)" stroke-width=".22"/>'
            % (extra_cls, f(x), f(y), f(cw), f(ch), f(CAP_R),
               f(x + .13), f(y + .13), f(cw - .26), f(ch - .26), f(CAP_R - .1),
               f(x + .11), f(y + .11), f(cw - .22), f(ch - .22), f(CAP_R - .1)))

def press_shade(cw, ch):
    return ('<rect class="shade" x="%s" y="%s" width="%s" height="%s" rx="%s" fill="url(#gPressShade)"/>'
            % (f(-cw / 2), f(-ch / 2), f(cw), f(ch), f(CAP_R)))

def boss(r=BOSS_R, dx=0.0):
    return ('<circle cx="%s" cy="-0.72" r="%s" fill="url(#gBossHalo)"/>'
            '<circle cx="%s" cy="1.2" r="%s" fill="url(#gBossShadow)"/>'
            '<circle cx="%s" cy="0" r="%s" fill="url(#gBossFace)"/>'
            '<circle cx="%s" cy="0" r="%s" fill="none" stroke="url(#gBossRim)" stroke-width=".6"/>'
            % (f(dx - .1), f(r + 1.25), f(dx + .22), f(r + 2.1), f(dx), f(r), f(dx), f(r - .3)))

def key_group(name, cx, cy, cw, ch, inner, title):
    return ('<g class="ctl key" data-name="%s" transform="translate(%s %s)"><title>%s</title><g class="mov">%s%s</g></g>'
            % (name, f(cx), f(cy), title, inner, press_shade(cw, ch)))

def round_key(name, col, row, title):
    cx, cy, cw, ch = cell(col, row)
    inner = cap_rect(cw, ch) + boss() + legend(name, 0, 0)
    return key_group(name, cx, cy, cw, ch, inner, title)

def white_key(name, col, title):
    cx, cy, cw, ch = cell(col, 4, 1, 2)
    pw, ph = 10.0, 26.1
    x, y = -pw / 2, -ph / 2
    r = pw / 2
    inner = (cap_rect(cw, ch) +
             '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="#fff" opacity=".6" filter="url(#fSoft)"/>'
             % (f(x - .3), f(y - .9), f(pw + .6), f(ph + .4), f(r)) +
             '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="#5f5550" opacity=".5" filter="url(#fSofter)"/>'
             % (f(x + .1), f(y + 1.35), f(pw + .5), f(ph + .3), f(r)) +
             '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="url(#gPillFace)"/>' % (f(x), f(y), f(pw), f(ph), f(r)) +
             '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="none" stroke="url(#gPillRim)" stroke-width=".5"/>'
             % (f(x + .25), f(y + .25), f(pw - .5), f(ph - .5), f(r - .25)) +
             '<rect x="%s" y="%s" width="%s" height="%s" rx="%s" fill="none" stroke="url(#gPillSide)" stroke-width=".45"/>'
             % (f(x + .25), f(y + .25), f(pw - .5), f(ph - .5), f(r - .25)))
    # x = 0 here is the key centre
    return key_group(name, cx, cy, cw, ch, inner, title)

def sharp_key(name, col, w, dot_at, title):
    """A cap w cells wide starting at col; its black dot sits on grid column `dot_at`."""
    cx, cy, cw, ch = cell(col, 3, w, 1)
    dx = GX + dot_at * P - cx
    rb, rw = 4.62, 4.98
    inner = (cap_rect(cw, ch) +
             '<circle cx="%s" cy="-0.6" r="%s" fill="url(#gBossHalo)"/>' % (f(dx - .1), f(rw + 1.1)) +
             '<circle cx="%s" cy="1.0" r="%s" fill="url(#gBossShadow)"/>' % (f(dx + .18), f(rw + 1.7)) +
             '<circle cx="%s" cy="0" r="%s" fill="url(#gBossFace)"/>' % (f(dx), f(rw)) +
             '<circle cx="%s" cy="0" r="%s" fill="none" stroke="url(#gBossRim)" stroke-width=".4"/>' % (f(dx), f(rw - .2)) +
             '<circle cx="%s" cy="0" r="%s" fill="url(#gBlack)"/>' % (f(dx), f(rb)) +
             '<circle cx="%s" cy="0" r="%s" fill="none" stroke="url(#gBlackRim)" stroke-width=".3"/>' % (f(dx), f(rb - .15)))
    return key_group(name, cx, cy, cw, ch, inner, title)

def knob(i, col):
    cx, cy, cw, ch = cell(col, 0, 2, 2)
    name, _ = KNOBS[i]
    ticks = []
    n = 72
    for t in range(n):
        a = 2 * math.pi * t / n
        r0, r1 = 4.45, 4.86
        ticks.append('M%s %sL%s %s' % (f(r0 * math.sin(a)), f(-r0 * math.cos(a)), f(r1 * math.sin(a)), f(-r1 * math.cos(a))))
    rot = ('<g class="rot">'
           '<circle r="4.86" fill="url(#gCollar)"/>'
           '<path d="%s" stroke="#6b605b" stroke-opacity=".13" stroke-width=".07" fill="none"/>'
           '<path d="M0 -4.0V-4.8" stroke="#4a403b" stroke-opacity=".6" stroke-width=".26" stroke-linecap="round"/>'
           '</g>' % ''.join(ticks))
    inner = (cap_rect(cw, ch) +
             # the recessed ring around the encoder
             '<circle r="9.25" fill="none" stroke="#000" stroke-opacity=".06" stroke-width=".5"/>'
             '<circle r="9.08" fill="none" stroke="#988c88" stroke-width=".2"/>'
             '<circle r="8.9" fill="none" stroke="#fff" stroke-opacity=".7" stroke-width=".18"/>'
             '<circle cx="-.1" cy="-.6" r="8.2" fill="url(#gBossHalo)" opacity=".5"/>'
             '<circle cx=".75" cy="1.85" r="7.5" fill="url(#gKnobShadow)"/>'
             '<g class="mov">' + rot +
             '<circle r="4.86" fill="none" stroke="url(#gCollarRim)" stroke-width=".42"/>'
             '<circle r="3.92" fill="#000" fill-opacity=".10"/>'
             '<circle r="3.86" fill="url(#gKnob%d)"/>'
             '<circle r="3.72" fill="none" stroke="#fff" stroke-opacity=".10" stroke-width=".2"/>'
             '<ellipse cx="-1.0" cy="-1.5" rx="2.2" ry="1.4" fill="url(#gSpec)" opacity=".16"/>'
             '<circle class="shade" r="4.9" fill="#2a221e" fill-opacity=".3"/>'
             '</g>' % i)
    return ('<g class="ctl knob" data-knob="%d" data-colour="%s" transform="translate(%s %s)"><title>%s encoder: wheel or drag to turn, click to press</title>%s</g>'
            % (i, name, f(cx), f(cy), name, inner))

def speaker():
    cx, cy, cw, ch = cell(0, 0, 2, 2)
    out = ['<g id="speaker" transform="translate(%s %s)">' % (f(cx), f(cy)), cap_rect(cw, ch)]
    pitch = 2.03
    for j in range(-6, 7):
        for i in range(-6, 7):
            if i * i + j * j > 6.62 ** 2 or (abs(i) == 6 and abs(j) >= 4) or (abs(j) == 6 and abs(i) >= 4):
                continue
            out.append('<use href="#hole" x="%s" y="%s"/>' % (f(i * pitch), f(j * pitch)))
    out.append('</g>')
    return ''.join(out)

def volume():
    cx, cy, cw, ch = cell(2, 0, 2, 1)
    kx = GX + 2.5 * P - cx            # knob over column 2
    sx = GX + 3.5 * P - cx            # square pad over column 3
    s = 10.6
    return ('<g id="volume" transform="translate(%s %s)">' % (f(cx), f(cy)) + cap_rect(cw, ch) +
            # square pad (inert)
            '<rect x="%s" y="%s" width="%s" height="%s" rx="1.7" fill="#6d625d" opacity=".38" filter="url(#fSofter)"/>'
            % (f(sx - s / 2 + .2), f(-s / 2 + 1.0), f(s + .2), f(s)) +
            '<rect x="%s" y="%s" width="%s" height="%s" rx="1.7" fill="#fff" opacity=".55" filter="url(#fSoft)"/>'
            % (f(sx - s / 2 - .2), f(-s / 2 - .7), f(s + .2), f(s)) +
            '<rect x="%s" y="%s" width="%s" height="%s" rx="1.7" fill="url(#gPillFace)"/>' % (f(sx - s / 2), f(-s / 2), f(s), f(s)) +
            '<rect x="%s" y="%s" width="%s" height="%s" rx="1.5" fill="none" stroke="url(#gPillRim)" stroke-width=".45"/>'
            % (f(sx - s / 2 + .22), f(-s / 2 + .22), f(s - .44), f(s - .44)) +
            # the volume knob: on the unit an analog level after the firmware; here the browser's playback level
            # (app.js turns the group .volrot about the knob's centre, data-cx)
            '<g class="volknob" data-cx="%s"><title>volume (the browser\'s playback level)</title>' % f(kx) +
            '<circle cx="%s" cy="1.3" r="6.2" fill="url(#gKnobShadow)"/>' % f(kx + .5) +
            '<circle cx="%s" cy="0" r="5.3" fill="url(#gCollar)"/>' % f(kx) +
            '<circle cx="%s" cy="0" r="5.1" fill="none" stroke="url(#gCollarRim)" stroke-width=".42"/>' % f(kx) +
            '<ellipse cx="%s" cy="-1.6" rx="3.2" ry="2.3" fill="url(#gSpec)" opacity=".45"/>' % f(kx - .9) +
            '<g class="volrot">' +
            '<circle cx="%s" cy="-2.45" r=".42" fill="#c9c2bf"/>' % f(kx + .3) +
            '<circle cx="%s" cy="-2.38" r=".42" fill="none" stroke="#fff" stroke-opacity=".8" stroke-width=".12"/>' % f(kx + .3) +
            '</g></g></g>')

# Display: the glass fills columns 4..7 of rows 0..1; the active area (480 x 216
# pixels, 2.222:1) is centred in it. Its size is worked out from TE's render of
# the tape screen in the product photo (an estimate: not measured on a unit).
SCREEN_W = 60.1
SCREEN_H = SCREEN_W * 216 / 480

def display():
    cx, cy, cw, ch = cell(4, 0, 4, 2)
    x, y = cx - cw / 2, cy - ch / 2
    sx, sy = cx - SCREEN_W / 2, cy - SCREEN_H / 2
    return ('<g id="display">'
            '<rect x="%s" y="%s" width="%s" height="%s" rx=".9" fill="url(#gGlass)"/>' % (f(x), f(y), f(cw), f(ch)) +
            '<rect x="%s" y="%s" width="%s" height="%s" rx=".8" fill="none" stroke="url(#gGlassRim)" stroke-width=".22"/>'
            % (f(x + .11), f(y + .11), f(cw - .22), f(ch - .22)) +
            '<rect x="%s" y="%s" width="%s" height="%s" fill="#000"/>' % (f(sx - .25), f(sy - .25), f(SCREEN_W + .5), f(SCREEN_H + .5)) +
            '<rect id="screen-area" x="%s" y="%s" width="%s" height="%s" fill="#000"/>' % (f(sx), f(sy), f(SCREEN_W), f(SCREEN_H)) +
            '<rect id="glass-area" x="%s" y="%s" width="%s" height="%s" rx=".9" fill="none"/>' % (f(x), f(y), f(cw), f(ch)) +
            '</g>')

def strip():
    """The aluminium strip right of the keys: mic hole, the slot with its cross, the name."""
    x = 279.55
    out = ['<g id="strip">']
    # microphone hole
    out.append('<circle cx="%s" cy="12.4" r=".38" fill="#111"/>' % f(x - .1))
    out.append('<path d="M%s 12.62a.38 .38 0 0 0 .7 0" fill="none" stroke="#fff" stroke-opacity=".6" stroke-width=".1"/>' % f(x - .45))
    # the vertical slot of small holes and its cross
    for k in range(26):
        y = 34.9 + k * 0.7
        out.append('<circle cx="%s" cy="%s" r=".16" fill="#3a3a3b"/>' % (f(x), f(y)))
    out.append('<path d="M275.0 39.95H284.2M%s 34.4V35.0" stroke="#5e5e5e" stroke-width=".1"/>' % f(x))
    # OP-1, reading upwards (TE's capitals)
    out.append('<g transform="translate(%s 81.2) rotate(-90)">%s</g>' % (f(x), te_text('OP-1', 0, 0, 4.9, sw=.24, color='#2f3134', gap=1.0)))
    # field badge
    out.append('<rect x="275.85" y="91.55" width="7.6" height="3.0" rx=".5" fill="none" stroke="#2f3134" stroke-width=".13"/>')
    out.append(lower_text('field', 279.65, 93.05, 1.85, sw=.14, color='#2f3134', gap=2.6))
    out.append('</g>')
    return ''.join(out)

def body():
    w, h, r = BODY_W, BODY_H, 3.9
    bx0, by0 = GX - 0.08, GY - 0.08
    bx1, by1 = GX + 17 * P + 0.08, GY + 6 * P + 0.08
    return ('<g id="body">'
            # power switch tab on the right edge
            '<rect x="286" y="77.9" width="5.2" height="9.9" rx=".7" fill="url(#gTab)"/>'
            '<rect x="286" y="77.9" width="5.2" height="9.9" rx=".7" fill="none" stroke="#7d7d7c" stroke-width=".12"/>'
            '<rect x="0" y="0" width="%s" height="%s" rx="%s" fill="url(#gAlu)"/>' % (f(w), f(h), f(r)) +
            '<rect x="0" y="0" width="%s" height="%s" rx="%s" fill="url(#gAluSide)"/>' % (f(w), f(h), f(r)) +
            '<rect x="0" y="0" width="%s" height="%s" rx="%s" fill="url(#pGrain)" opacity=".55"/>' % (f(w), f(h), f(r)) +
            # chamfered edge: bright on top, darker towards the bottom
            '<rect x=".35" y=".35" width="%s" height="%s" rx="%s" fill="none" stroke="url(#gAluEdge)" stroke-width=".7"/>'
            % (f(w - .7), f(h - .7), f(r - .35)) +
            '<rect x=".85" y=".85" width="%s" height="%s" rx="%s" fill="none" stroke="#fff" stroke-opacity=".35" stroke-width=".18"/>'
            % (f(w - 1.7), f(h - 1.7), f(r - .85)) +
            '<rect x=".04" y=".04" width="%s" height="%s" rx="%s" fill="none" stroke="#7b7b7a" stroke-width=".08"/>'
            % (f(w - .08), f(h - .08), f(r)) +
            # the dark bed the keys sit in
            '<rect x="%s" y="%s" width="%s" height="%s" rx=".9" fill="#151618"/>' % (f(bx0 - .25), f(by0 - .25), f(bx1 - bx0 + .5), f(by1 - by0 + .5)) +
            '<rect x="%s" y="%s" width="%s" height="%s" rx=".9" fill="none" stroke="#fff" stroke-opacity=".45" stroke-width=".14"/>'
            % (f(bx0 - .32), f(by0 - .32), f(bx1 - bx0 + .64), f(by1 - by0 + .64)) +
            '</g>')

def finish():
    """Fine matte grain and one soft light falloff over the whole key bed (they do not take clicks)."""
    x0, y0 = GX - .3, GY - .3
    w, h = 17 * P + .6, 6 * P + .6
    return ('<g id="finish" pointer-events="none">'
            '<rect x="%s" y="%s" width="%s" height="%s" fill="url(#pGrain)" opacity=".22"/>' % (f(x0), f(y0), f(w), f(h)) +
            '<rect x="0" y="0" width="%s" height="%s" rx="3.9" fill="url(#gLight)"/>' % (f(BODY_W), f(BODY_H)) +
            '</g>')

# ---------------------------------------------------------------- layout
def controls():
    out = []
    out.append(round_key('help', 2, 1, 'help'))
    out.append(round_key('metronome', 3, 1, 'metronome'))
    out.append(round_key('mic', 16, 0, 'input'))
    out.append(round_key('com', 16, 1, 'COM'))
    row2 = ['synth', 'drum', 'tape', 'mixer', 't1', 't2', 't3', 't4',
            's1', 's2', 's3', 's4', 's5', 's6', 's7', 's8', 'seq']
    titles = {'t1': 'T1', 't2': 'T2', 't3': 'T3', 't4': 'T4', 'seq': 'sequencer'}
    for c, n in enumerate(row2):
        out.append(round_key(n, c, 2, titles.get(n, ('sound ' + n[1]) if n[0] == 's' and n[1:].isdigit() else n)))
    for c, n in enumerate(['lift', 'drop', 'split']):
        out.append(round_key(n, c, 3, n))
    for c, n in enumerate(['rec', 'play', 'stop']):
        out.append(round_key(n, c, 4, {'rec': 'record'}.get(n, n)))
    for c, n in enumerate(['oct_down', 'oct_up', 'shift']):
        out.append(round_key(n, c, 5, {'oct_down': 'octave down', 'oct_up': 'octave up'}.get(n, n)))
    # sharps: (keymap name, first column, width in cells, dot on grid column, note)
    sharps = [('p1', 3, 1.5, 4, 'F#3'), ('p3', 4.5, 1, 5, 'G#3'), ('p5', 5.5, 1.5, 6, 'A#3'),
              ('p8', 7, 1.5, 8, 'C#4'), ('p10', 8.5, 1.5, 9, 'D#4'),
              ('p13', 10, 1.5, 11, 'F#4'), ('p15', 11.5, 1, 12, 'G#4'), ('p17', 12.5, 1.5, 13, 'A#4'),
              ('p20', 14, 1.5, 15, 'C#5'), ('p22', 15.5, 1.5, 16, 'D#5')]
    for n, c, w, d, note in sharps:
        out.append(sharp_key(n, c, w, d, note))
    whites = [('p0', 'F3'), ('p2', 'G3'), ('p4', 'A3'), ('p6', 'B3'), ('p7', 'C4'), ('p9', 'D4'), ('p11', 'E4'),
              ('p12', 'F4'), ('p14', 'G4'), ('p16', 'A4'), ('p18', 'B4'), ('p19', 'C5'), ('p21', 'D5'), ('p23', 'E5')]
    for i, (n, note) in enumerate(whites):
        out.append(white_key(n, 3 + i, note))
    for i in range(4):
        out.append(knob(i, 8 + 2 * i))
    return ''.join(out)

def main():
    global G
    G = load_glyphs()
    hole = ('<symbol id="hole" overflow="visible"><circle r=".52" fill="url(#gHole)"/>'
            '<path d="M-.4 .2A.47 .47 0 0 0 .4 .2" fill="none" stroke="#fff" stroke-opacity=".55" stroke-width=".09"/></symbol>')
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" id="op1" viewBox="%s" preserveAspectRatio="xMidYMid meet" '
           'role="img" aria-label="OP-1 field">' % ' '.join(f(v) for v in VB) +
           '<!-- Original drawing generated by make_device.py; legends use TE glyphs from the owner\'s unit. -->' +
           defs().replace('</defs>', hole + '</defs>') +
           body() + speaker() + volume() + display() + controls() + strip() + finish() +
           '</svg>\n')
    with open(OUT, 'w') as fh:
        fh.write(svg)
    print('wrote %s (%d bytes)' % (OUT, len(svg)))

if __name__ == '__main__':
    main()
