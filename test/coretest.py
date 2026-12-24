#!/usr/bin/env python3
"""Test of the Shell version (host/iconswapglow) with an independent icon reader.

  coretest.py                      made-up icons in a temporary directory
  coretest.py <disk> <glow>...     a COPY of <disk> with real collections
"""
import os, shutil, struct, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
PROG = os.path.join(HERE, '..', 'host', 'iconswapglow')
os.environ['ICONSWAPGLOW_DEFAULTS'] = '/nonexistent'            # not the ones of whoever runs this
def L(d, o): return struct.unpack('>I', d[o:o+4])[0]
def W(d, o): return struct.unpack('>H', d[o:o+2])[0]

def parse(d):
    """Everything in the icon that is not the picture, and the picture."""
    if d[:2] != b'\xe3\x10': return None
    o = 78; keep = {}; pic = {}
    keep['type'] = d[48]; keep['pos'] = d[58:66]; keep['stack'] = d[74:78]
    pic['size'] = d[12:18]
    if L(d, 66): keep['drawer'] = d[o:o+56]; o += 56
    for n, f in ((1, 22), (2, 26)):
        if L(d, f):
            l = 20 + ((W(d, o+4) + 15) // 16 * 2 * W(d, o+6) * W(d, o+8) if L(d, o+10) else 0)
            pic[n] = d[o:o+l]; o += l
    def s():
        nonlocal o
        l = L(d, o); r = d[o+4:o+4+l]; o += 4 + l; return r
    keep['deftool'] = s() if L(d, 50) else b''
    keep['tools'] = []
    if L(d, 54):
        n = L(d, o) // 4 - 1; o += 4
        keep['tools'] = [s() for _ in range(n)]
    f = d.find(b'FORM', o)
    pic['form'] = d[f:] if f >= 0 and d[f+8:f+12] == b'ICON' else b''
    if pic['form']: pic['form'] = pic['form'][:L(d, f+4) + 8]
    t = keep['tools']
    pic['new'] = [x for x in t if x[:4] in (b'IM1=', b'IM2=')]
    keep['tools'] = [x for x in t if x[:4] not in (b'IM1=', b'IM2=') and not x.startswith(b"*** DON'T")
                     and x != b' \0']
    if 'drawer' in keep: keep['d2'] = d[o:o+6] if d[47] == 1 and not (f == o) else b''
    if len(keep.get('d2', b'')) < 6: keep['d2'] = b''        # cut off: worth nothing
    return keep, pic

def snap(root):
    r = {}
    for p, _, fs in os.walk(root):
        for f in fs:
            x = os.path.join(p, f)
            if not os.path.islink(x): r[os.path.relpath(x, root)] = open(x, 'rb').read()
    return r

def run(*a, env=None, rc=0):
    r = subprocess.run([PROG, *a], capture_output=True, env=dict(os.environ, **(env or {})))
    out = r.stdout.decode('latin-1')
    assert r.returncode == rc, (a, r.returncode, out[-600:], r.stderr[-300:])
    return out

ALL = ['DRAWERS', 'PROGRAMS', 'DOCUMENTS', 'DISKS']
def cycle(fix, glow, extra):
    froms = ['FROM=' + glow[0]] + (['FROM2=' + glow[1]] if len(glow) > 1 else [])
    before = snap(fix)
    forms = set()
    for g in glow: forms |= {parse(d)[1]['form'] for n, d in snap(g).items()
                             if n.lower().endswith('.info') and d[:2] == b'\xe3\x10'}
    run(fix, *froms, *extra, 'LIST')
    assert snap(fix) == before, 'LIST changed something'
    out = run(fix, *froms, *extra, 'REPLACE', 'QUIET')
    after = snap(fix)
    changed = [n for n in before if after.get(n) != before[n]]
    new = [n for n in after if n not in before]
    assert len(new) == 1 and new[0].startswith('IconSwapGlow.undo'), new
    assert set(before) <= set(after)
    for n in changed:
        a, b = parse(before[n]), parse(after[n])
        assert n.lower().endswith('.info')
        assert a[0] == b[0], (n, a[0], b[0])
        assert b[1]['form'] and b[1]['form'] in forms and not b[1]['new'], n
    print('  %-60s %4d changed' % (' '.join(extra), len(changed)), out.strip().splitlines()[-1])
    return before, len(changed)

def undo(fix, before):
    run(fix, 'UNDO')
    assert snap(fix) == before, 'undo is not exact'

def real(disk, glow):
    tmp = tempfile.mkdtemp()
    try:
        fix = os.path.join(tmp, 'disk')
        shutil.copytree(disk, fix, symlinks=True)
        for extra in (['DRAWERS'], ['DRAWERS', 'DEFAULTS'], ALL, ALL + ['DEFAULTS', 'NEWICONS']):
            b, n = cycle(fix, glow, extra); assert n
            undo(fix, b)
        # two runs on top of each other, taken back one by one
        b1, _ = cycle(fix, glow, ['DRAWERS']); b2, _ = cycle(fix, glow, ALL + ['DEFAULTS'])
        undo(fix, b2); undo(fix, b1)
    finally: shutil.rmtree(tmp)

# ---- made-up icons
def image(w, h, fill): 
    return struct.pack('>hhHHHIBBI', 0, 0, w, h, 2, 1, 3, 0, 0) + bytes([fill]) * ((w + 15) // 16 * 2 * h * 2)
def icon(typ, w=16, h=8, fill=0x55, tools=(), deftool=b'', glow=None, second=False, v2=True, x=11, y=22):
    dr = typ in (1, 2, 5)
    d = bytearray(78); d[0:4] = b'\xe3\x10\0\1'
    struct.pack_into('>HHHH', d, 12, w, h, 6 if second else 5, 1)
    struct.pack_into('>II', d, 22, 1, 1 if second else 0)
    d[47] = 1 if dr and v2 else 0; d[48] = typ
    struct.pack_into('>IIIIIII', d, 50, bool(deftool), bool(tools), x, y, dr, 0, 8192)
    d = bytes(d)
    if dr: d += bytes(range(56))
    d += image(w, h, fill)
    if second: d += image(w, h, fill ^ 0xFF)
    st = lambda s: struct.pack('>I', len(s) + 1) + s + b'\0'
    if deftool: d += st(deftool)
    if tools: d += struct.pack('>I', 4 * (len(tools) + 1)) + b''.join(st(t) for t in tools)
    if dr and v2: d += b'\0\0\0\2\0\1'
    if glow is not None:
        pal = bytes([glow, 1, 2, 250, 251, 252])
        pix = bytes(i % 2 for i in range(w * h))
        im = struct.pack('>BBBBBBHH', 0, 1, 3, 0, 0, 1, len(pix) - 1, len(pal) - 1) + pix + pal
        face = struct.pack('>BBBBH', w - 1, h - 1, 0, 0x11, 5)
        body = b'ICONFACE' + struct.pack('>I', 6) + face + b'IMAG' + struct.pack('>I', len(im)) + im + b'\0' * (len(im) & 1)
        d += b'FORM' + struct.pack('>I', len(body)) + body
    return d

def synthetic():
    tmp = tempfile.mkdtemp()
    fix, g = os.path.join(tmp, 'fix'), os.path.join(tmp, 'glow')
    def put(root, name, data):
        p = os.path.join(root, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data)
    try:
        put(g, 'Tools.info', icon(2, 40, 40, glow=1)); put(g, 'Sys/def_drawer.info', icon(2, 41, 41, glow=2, second=True))
        put(g, 'Sys/def_tool.info', icon(3, 30, 30, glow=3)); put(g, 'Edit.info', icon(3, 31, 31, glow=4))
        put(g, 'Tools/Commodities.info', icon(2, 32, 32, glow=5)); put(g, 'Old/Plain.info', icon(2))
        put(fix, 'Tools.info', icon(2)); put(fix, 'Tools/COMMODITIES.info', icon(2, v2=False))
        put(fix, 'My Stuff.info', icon(2, second=True)); put(fix, 'Tools/Edit.info', icon(3, tools=[b'DONOTWAIT', b'(X=1)']))
        put(fix, 'Tools/Edit2.info', icon(2)); put(fix, 'Already.info', icon(2, glow=9))
        put(fix, 'NI.info', icon(3, tools=[b'KEEP=1', b' ', b"*** DON'T EDIT THE FOLLOWING LINES!! ***", b'IM1=C1)!!abc']))
        put(fix, 'Text.info', icon(4, deftool=b'SYS:Utilities/More', tools=[b' ', b'A']))
        put(fix, 'png.info', b'\x89PNG' + bytes(200)); put(fix, 'cut.info', icon(2)[:120]); put(fix, 'empty.info', b'')
        good = icon(2)
        for i in range(0, len(good), 7): put(fix, 'bad/t%d.info' % i, good[:i])
        for i in range(12, 140): put(fix, 'bad/f%d.info' % i, good[:i] + b'\xff' + good[i+1:])
        argb = icon(2) + b'FORM\0\0\0\x1aICONFACE\0\0\0\6\x0f\x07\0\x11\0\0ARGB\0\0\0\0'
        put(fix, 'Argb.info', argb); put(g, 'Tools2.info', argb); put(fix, 'Tools2.info', icon(2))
        put(fix, 'Hollow.info', argb[:-8].replace(b'\x1aICON', b'\x12ICON'))
        for extra, want in ((['DRAWERS'], None), (['DRAWERS', 'DEFAULTS'], None), (ALL + ['DEFAULTS', 'NEWICONS'], None)):
            b, n = cycle(fix, [g], extra); undo(fix, b)
        o = run(fix, 'FROM=' + g, 'DEFAULTS')
        assert 'Argb' not in o and '[x] Hollow.info' in o and [l for l in o.split('\n') if 'Tools2' in l][0].endswith('default icon')
        assert '[x] My Stuff.info' in o and 'default icon' in o and 'Edit.info' not in o
        b, _ = cycle(fix, [g], ALL + ['DEFAULTS', 'NEWICONS'])
        a = snap(fix)
        ni = parse(a['NI.info'])[0]['tools']; assert ni == [b'KEEP=1\0'], ni
        assert a['Text.info'] == b['Text.info']                       # nothing to give a document
        assert parse(a['Tools/COMMODITIES.info'])[1]['size'][:4] == struct.pack('>HH', 32, 32)
        # the user's default icons: alone, and before the collection's.  A program icon is good enough for a drawer.
        c2 = snap(fix); undo(fix, b); defs = {'ICONSWAPGLOW_DEFAULTS': os.path.join(tmp, 'defs')}
        assert 'No default icon' in run(fix, 'DEFAULTS', env=defs, rc=10)
        put(defs['ICONSWAPGLOW_DEFAULTS'], 'def_drawer.info', icon(2)); run(fix, 'DEFAULTS', env=defs, rc=10)     # not a GlowIcon
        put(defs['ICONSWAPGLOW_DEFAULTS'], 'def_drawer.info', icon(3, 50, 50, glow=7))
        for a1 in ([], ['FROM=' + g]):
            run(fix, *a1, 'DEFAULTS', 'REPLACE', env=defs); z = snap(fix)
            assert parse(z['My Stuff.info'])[1]['size'][:4] == struct.pack('>HH', 50, 50) and z['Text.info'] == b['Text.info']
            assert parse(z['Tools.info'])[1]['size'][:4] == (struct.pack('>HH', 40, 40) if a1 else struct.pack('>HH', 50, 50))
            undo(fix, b)
        run(fix, 'FROM=' + g, *ALL, 'DEFAULTS', 'NEWICONS', 'REPLACE'); assert snap(fix) == c2
        # a pack: GlowIcons only, no settings, the user's default first, never into something that is there
        src = os.path.join(tmp, 'src'); pack = os.path.join(tmp, 'pack')
        put(src, 'A/Ed.info', icon(3, 30, 30, glow=3, tools=[b'PASSWORD=x'], deftool=b'Work:Secret', second=True)); put(src, 'A/Ed', b'program')
        put(src, 'B/Ed.info', icon(3, 30, 30, glow=3)); put(src, 'A/Doc.info', icon(4, 20, 20, glow=5)); put(src, 'B/Doc.info', icon(4, 20, 20, glow=5))
        put(src, 'C/Doc.info', icon(4, 20, 20, glow=6)); put(src, 'Dr.info', icon(2, 21, 21, glow=8)); put(src, 'Plain.info', icon(2))
        put(src, 'S/def_drawer.info', icon(2, 40, 40, glow=9)); put(src, 'S/def_tool.info', icon(3, 40, 40, glow=9)); s0 = snap(src)
        assert '7 GlowIcons' in run(src, 'EXPORT=' + pack, env=defs); z = snap(pack)
        eds = [n for n in z if n.endswith('Ed.info')]; assert len(eds) == 1 and len(z) == 7, sorted(z)
        assert {n for n in z if n not in eds} == {'A/Doc.info', 'B/Doc.info', 'C/Doc.info', 'Dr.info', 'S/def_tool.info', 'def_drawer.info'}
        for n, d in z.items():
            k, p2 = parse(d); assert b'PASSWORD' not in d and b'Secret' not in d and not k['tools'] and not k['deftool'] and p2['form'], n
            assert k['pos'] == bytes([128, 0, 0, 0] * 2) and (k['type'] != 2 or k['drawer'] and k['d2'] == bytes(6)), (n, k)
        k, p2 = parse(z['def_drawer.info']); assert k['type'] == 2 and p2['size'][:4] == struct.pack('>HH', 50, 50)
        run(src, 'EXPORT=' + pack, env=defs); assert snap(os.path.join(pack, 'IconPack')) == z and all(snap(pack)[n] == z[n] for n in z)
        run(src, 'EXPORT=' + pack); assert os.path.isdir(os.path.join(pack, 'IconPack2')) and snap(src) == s0
        run(src + '/B/Nothing', 'EXPORT=' + pack, rc=10); run(src, 'EXPORT=/nonexistent/a/b', rc=10)
        # GlowIcons with only a dot as planar picture
        def dot(typ, glow, **k):                                # a 40x40 GlowIcon, 4x4 planar
            big, o = icon(typ, 40, 40, glow=glow, **k), icon(typ, 4, 4, fill=0, **k); return o + big[big.index(b'FORM'):]
        pl = os.path.join(tmp, 'pl'); gd = os.path.join(tmp, 'gd'); olds = os.path.join(tmp, 'olds')
        put(gd, 'Tool.info', dot(3, 7)); put(pl, 'Tool.info', icon(3, 20, 12, fill=0x33, second=True, tools=[b'A=1'])); o0 = open(os.path.join(pl, 'Tool.info'), 'rb').read()
        run(pl, 'FROM=' + gd, *ALL, 'REPLACE'); k, p2 = parse(snap(pl)['Tool.info']); k0, p0 = parse(o0)       # keeps the old one
        assert k == k0 and p2['form'] == parse(dot(3, 7))[1]['form'] and [p2[x] for x in ('size', 1, 2)] == [p0[x] for x in ('size', 1, 2)]
        run(pl, 'UNDO'); assert snap(pl)['Tool.info'] == o0
        put(pl, 'Tool.info', dot(3, 7, tools=[b'B=2'])); put(pl, 'X/Dr.info', dot(2, 8)); put(pl, 'Fine.info', icon(3, 40, 40, glow=1)); put(pl, 'Old.info', icon(3))
        put(olds, 'Tool.info', icon(3, 21, 13, fill=0x33)); put(olds, 'X/Dr.info', icon(3, 22, 14)); b1 = snap(pl)      # Dr: other kind, so made
        assert '2 GlowIcons' in run(pl, 'PLANAR', 'FROM=' + olds); z = snap(pl)
        assert z['Fine.info'] == b1['Fine.info'] and z['Old.info'] == b1['Old.info']
        k, p2 = parse(z['Tool.info']); q = parse(icon(3, 21, 13, fill=0x33))[1]; assert p2[1] == q[1] and p2['size'] == q['size'] and k['tools'] == [b'B=2\0']
        k, p2 = parse(z['X/Dr.info']); assert p2['size'][:4] == struct.pack('>HH', 40, 40) and len(p2[1]) == 20 + 2 * 6 * 40 and any(p2[1][20:]) and 2 not in p2
        for n in ('Tool.info', 'X/Dr.info'): assert parse(z[n])[1]['form'] == parse(b1[n])[1]['form'] and parse(z[n])[0] == parse(b1[n])[0]
        assert '0 GlowIcons' in run(pl, 'PLANAR')
        d = bytearray(z['Tool.info']); d[58:66] = struct.pack('>II', 7, 8); open(os.path.join(pl, 'Tool.info'), 'wb').write(d)     # moved since
        run(pl, 'UNDO'); d = bytearray(b1['Tool.info']); d[58:66] = struct.pack('>II', 7, 8); assert snap(pl) == {**b1, 'Tool.info': bytes(d)}
        # moved on Workbench since: undo gives the picture back, not the old place
        p = os.path.join(fix, 'Tools.info'); d = bytearray(a['Tools.info']); d[58:66] = struct.pack('>II', 77, 88)
        open(p, 'wb').write(d); run(fix, 'UNDO')
        d = open(p, 'rb').read(); assert d == icon(2, x=77, y=88), 'moved icon'
        open(p, 'wb').write(b['Tools.info']); assert snap(fix) == b
        # a write that fails half way: the old icon must be back
        run(fix, 'FROM=' + g, 'REPLACE', env={'ICONSWAPGLOW_WRITE_FAIL': 'Tools.info'}, rc=10)
        assert snap(fix)['Tools.info'] == b['Tools.info'], 'half written icon'
        run(fix, 'UNDO'); assert snap(fix) == b
        # an undo file that was cut off
        run(fix, 'FROM=' + g, 'REPLACE'); u = os.path.join(fix, 'IconSwapGlow.undo1'); ud = open(u, 'rb').read()
        first = snap(fix); open(u, 'wb').write(ud[:-3]); run(fix, 'UNDO')
        left = [n for n in b if snap(fix)[n] != b[n]]; assert len(left) == 1, left
        for n in b: open(os.path.join(fix, n), 'wb').write(b[n])
        run(fix, 'UNDO', rc=5); run('/nonexistent', 'FROM=' + g, rc=10); run(fix, 'FROM=' + fix + '/bad', rc=10)
    finally: shutil.rmtree(tmp)

synthetic()
if len(sys.argv) > 2: real(sys.argv[1], sys.argv[2:])
print('coretest: all OK')
