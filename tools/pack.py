#!/usr/bin/env python3
"""Compile a Spine 3.8 JSON + atlas text + atlas PNG into PS2-friendly files.
Usage: pack.py skeleton.json atlas.atlas atlas.png outdir
Writes outdir/SKEL.SPB and outdir/ATLAS.TEX (8-bit paletted, GS-swizzled CLUT).
Supports: region attachments, bone/slot/IK data, rotate/translate/scale/shear,
attachment + color timelines, linear/stepped/bezier curves."""
import json, struct, sys, os
from PIL import Image

MODES = {'normal': 0, 'onlyTranslation': 1, 'noRotationOrReflection': 2, 'noScale': 3, 'noScaleOrReflection': 4}
BLEND = {'normal': 0, 'additive': 1, 'multiply': 2, 'screen': 3}
TY = {'rotate': 0, 'translate': 1, 'scale': 2, 'shear': 3}
DEF = {0: (0, 0), 1: (0, 0), 2: (1, 1), 3: (0, 0)}

def rgba(h):
    h = (h or 'ffffffff').ljust(8, 'f')
    return [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4, 6)]

def parse_atlas(path):
    regs, cur = {}, None
    for ln in open(path, encoding='utf8').read().splitlines():
        if not ln.strip():
            cur = None; continue
        if ln.startswith(' ') and cur is not None:
            k, v = [s.strip() for s in ln.split(':', 1)]
            cur[k] = [int(x) for x in v.split(',')] if k in ('xy', 'size', 'orig', 'offset') else v
        elif ':' not in ln and not ln.strip().endswith('.png'):
            cur = regs.setdefault(ln.strip(), {})
    return regs

def curve(f):
    c = f.get('curve')
    if c == 'stepped': return 1, [0, 0, 0, 0]
    if isinstance(c, list) and len(c) >= 4: return 2, c[:4]
    if isinstance(c, (int, float)): return 2, [c, f.get('c2', 0), f.get('c3', 1), f.get('c4', 1)]
    return 0, [0, 0, 0, 0]

def main(jp, ap, pp, out):
    d = json.load(open(jp, encoding='utf8')); regs = parse_atlas(ap)
    os.makedirs(out, exist_ok=True)
    bones, slots = d['bones'], d['slots']
    bi = {b['name']: i for i, b in enumerate(bones)}; si = {s['name']: i for i, s in enumerate(slots)}
    skins = d['skins']
    skin = (next((s for s in skins if s['name'] == 'default'), skins[0])['attachments']
            if isinstance(skins, list) else skins['default'])
    atts, aidx = [], {}
    for sname, m in skin.items():
        for aname, a in m.items():
            if a.get('type', 'region') != 'region':
                print('skip non-region attachment', sname, aname); continue
            r = regs.get(a.get('path', aname))
            if not r:
                print('no atlas region for', aname); continue
            if r.get('rotate') != 'false' or r.get('offset') != [0, 0]:
                print('warn: rotated/trimmed region unsupported:', aname)
            aidx[(si[sname], aname)] = len(atts); atts.append((si[sname], a, r))
    iks = sorted(d.get('ik', []), key=lambda k: k.get('order', 0))
    anims = list(d['animations'].items())
    o = bytearray(b'SPB1')
    o += struct.pack('<5H', len(bones), len(slots), len(atts), len(iks), len(anims))
    for b in bones:
        o += struct.pack('<hBB8f', bi.get(b.get('parent'), -1), MODES[b.get('transform', 'normal')], 0,
            b.get('x', 0), b.get('y', 0), b.get('rotation', 0), b.get('scaleX', 1), b.get('scaleY', 1),
            b.get('shearX', 0), b.get('shearY', 0), b.get('length', 0))
    for s in slots:
        o += struct.pack('<hhB3x4f', bi[s['bone']], aidx.get((si[s['name']], s.get('attachment')), -1),
                         BLEND[s.get('blend', 'normal')], *rgba(s.get('color')))
    for sl, a, r in atts:
        o += struct.pack('<hh7f4f4H', sl, 0, a.get('x', 0), a.get('y', 0), a.get('rotation', 0),
            a.get('scaleX', 1), a.get('scaleY', 1), a['width'], a['height'], *rgba(a.get('color')),
            *r['xy'], *r['size'])
    for k in iks:
        t = k['bones']
        o += struct.pack('<BxhhhfbB', len(t), bi[t[0]], bi[t[1]] if len(t) > 1 else -1, bi[k['target']],
            k.get('mix', 1), 1 if k.get('bendPositive', True) else -1,
            (1 if k.get('compress') else 0) | (2 if k.get('stretch') else 0) | (4 if k.get('uniform') else 0))
    for name, an in anims:
        bt = [(bi[b], TY[t], fr) for b, tl in an.get('bones', {}).items() for t, fr in tl.items()]
        st = [(si[s], t, fr) for s, tl in an.get('slots', {}).items() for t, fr in tl.items() if t in ('attachment', 'color')]
        for k in ('drawOrder', 'events', 'deform', 'ik', 'transform'):
            if an.get(k): print('warn: animation timeline ignored:', k)
        dur = max([f.get('time', 0) for _, _, fr in bt + st for f in fr] + [0])
        o += struct.pack('<24sfHH', name.encode()[:23], dur, len(bt), len(st))
        for b, ty, fr in bt:
            o += struct.pack('<hBxH', b, ty, len(fr))
            for f in fr:
                v = (f.get('angle', 0), 0) if ty == 0 else (f.get('x', DEF[ty][0]), f.get('y', DEF[ty][1]))
                ct, c = curve(f)
                o += struct.pack('<3fB3x4f', f.get('time', 0), v[0], v[1], ct, *c)
        for s, t, fr in st:
            o += struct.pack('<hBxH', s, 0 if t == 'attachment' else 1, len(fr))
            for f in fr:
                ct, c = curve(f)
                att = aidx.get((s, f.get('name')), -1) if t == 'attachment' else 0
                col = rgba(f.get('color')) if t == 'color' else [1, 1, 1, 1]
                o += struct.pack('<fhBx4f4f', f.get('time', 0), att, ct, *col, *c)
    open(os.path.join(out, 'SKEL.SPB'), 'wb').write(o)
    im = Image.open(pp).convert('RGBA')
    q = im.quantize(256, method=Image.FASTOCTREE, dither=Image.NONE)
    pal = (q.getpalette('RGBA') + [0] * 1024)[:1024]
    sw = bytearray(1024)
    for i in range(256):                      # swap bits 3/4: PS2 CSM1 CLUT layout
        j = (i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1)
        r, g, b, a = pal[i * 4:i * 4 + 4]
        sw[j * 4:j * 4 + 4] = bytes([r, g, b, (a + 1) // 2])   # GS alpha: 0x80 = opaque
    open(os.path.join(out, 'ATLAS.TEX'), 'wb').write(struct.pack('<2I', *im.size) + sw + q.tobytes())
    print(f'bones={len(bones)} slots={len(slots)} regions={len(atts)} ik={len(iks)} anims={[a for a, _ in anims]}')

if __name__ == '__main__':
    if len(sys.argv) != 5: sys.exit(__doc__)
    main(*sys.argv[1:])
