#!/usr/bin/env python3
"""The window (host/iconswapglow-gui) driven by a script, without a display."""
import os, shutil, subprocess, sys, tempfile
sys.argv = sys.argv[:1]
import coretest as c                                    # runs the core test first
GUI = os.path.join(c.HERE, '..', 'host', 'iconswapglow-gui')
def gui(tmp, size, lines, rc=0):
    s = os.path.join(tmp, 'script'); open(s, 'w').write('\n'.join(lines) + '\n')
    r = subprocess.run([GUI], capture_output=True, timeout=60, env=dict(os.environ, ICONSWAPGLOW_GUI_HEADLESS='1',
                       ICONSWAPGLOW_GUI_SIZE=size, ICONSWAPGLOW_GUI_SCRIPT=s))
    out = r.stdout.decode('latin-1')
    assert r.returncode == rc, (r.returncode, out[-1500:], r.stderr.decode()[-2500:])
    return out
FIXCH, ICONCH, PROGRAMS, PICK, GENERIC, TICKALL, REPLACE, UNDO = 3, 5, 8, 12, 13, 14, 16, 17
for size in ('800x600', '640x256'):
    tmp = tempfile.mkdtemp()
    fix, g = os.path.join(tmp, 'fix'), os.path.join(tmp, 'glow')
    def put(root, name, data):
        p = os.path.join(root, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data)
    for n, d in (('A.info', c.icon(2, 40, 40, glow=1)), ('def_drawer.info', c.icon(2, 41, 41, glow=2)),
                 ('Ed.info', c.icon(3, 30, 30, glow=3)), ('def_tool.info', c.icon(3, 31, 31, glow=4))): put(g, n, d)
    for n in 'ABC': put(fix, n + '.info', c.icon(2))
    put(fix, 'A/Ed.info', c.icon(3)); put(fix, 'A/Other.info', c.icon(3, tools=[b'X=1']))
    before = c.snap(fix)
    start = ['gadid %d' % FIXCH, 'set 2 ' + fix, 'gadid %d' % ICONCH, 'set 2 ' + g]
    size_of = lambda n: c.parse(c.snap(fix)[n])[1]['size'][:4]
    wh = lambda a: bytes([0, a, 0, a])
    # as suggested: A by name, B and C the default drawer, programs untouched
    gui(tmp, size, start + ['gadid %d' % REPLACE])
    assert [size_of(n + '.info') for n in 'ABC'] == [wh(40), wh(41), wh(41)], size
    assert c.snap(fix)['A/Ed.info'] == before['A/Ed.info']
    o = gui(tmp, size, start + ['gadid %d' % UNDO, 'dump'])
    assert c.snap(fix) == before and '"Undo"' in o and 'DISABLED' in o.split('"Undo"')[1].split('\n')[0]
    # a picked picture for every selected line: down, shift is not scriptable, Ctrl-A is
    key = ['key 1']
    gui(tmp, size, start + ['gadid %d' % PROGRAMS] + key + ['gadid %d' % PICK, 'wclick 40 60', 'enter', 'gadid %d' % REPLACE])
    s = {size_of(n) for n in before}
    assert len(s) == 1 and s != {wh(16)}, (size, s)
    c.undo(fix, before)
    # "Make default": writes the file (makes the drawer), and the main window uses it at once
    os.environ['ICONSWAPGLOW_DEFAULTS'] = os.path.join(tmp, 'defs')
    gui(tmp, size, start + key + ['gadid %d' % PICK, 'wclick 40 60', 'gadid 6', 'esc', 'gadid %d' % REPLACE])
    d = open(os.path.join(tmp, 'defs', 'def_drawer.info'), 'rb').read()
    assert d == open(os.path.join(g, 'A.info'), 'rb').read() and {size_of(n + '.info') for n in 'ABC'} == {wh(40)}
    c.undo(fix, before)
    os.environ['ICONSWAPGLOW_DEFAULTS'] = '/nonexistent/x'
    gui(tmp, size, start + key + ['gadid %d' % PICK, 'wclick 40 60', 'gadid 6', 'esc'])
    assert not os.path.exists('/nonexistent')
    # the window with the default icons: fill, choose for a program, clear; a cleared default is gone from the list
    defs = os.environ['ICONSWAPGLOW_DEFAULTS'] = os.path.join(tmp, 'defs2'); rd = lambda *p: open(os.path.join(*p), 'rb').read()
    gui(tmp, size, ['gadid 19', 'expect Default icons', 'gadid 20', 'set 2 ' + g, 'expect Default icons', 'esc'])
    assert sorted(os.listdir(defs)) == ['def_drawer.info', 'def_tool.info'] and rd(defs, 'def_drawer.info') == rd(g, 'def_drawer.info')
    gui(tmp, size, ['gadid 19', 'gadid 13', 'gadid 3', 'set 2 ' + g, 'wclick 130 60', 'enter', 'gadid 21'])
    assert rd(defs, 'def_tool.info') == rd(g, 'Ed.info')
    gui(tmp, size, start[:2] + key + ['gadid 13', 'gadid 19', 'gadid 12', 'esc', 'wclick 60 100', 'gadid %d' % REPLACE])
    assert os.listdir(defs) == ['def_tool.info'] and c.snap(fix) == before
    # export: from, to; the new drawer IconPack in a drawer that is not empty
    gui(tmp, size, start[:2] + ['gadid 20', 'set 2 ' + g, 'set 2 ' + tmp])
    assert sorted(c.snap(os.path.join(tmp, 'IconPack'))) == ['A.info', 'Ed.info', 'def_drawer.info', 'def_tool.info']
    # cancel, about, empty choices, quit
    gui(tmp, size, start + ['gadid %d' % PICK, 'expect Now', ] if 0 else start + key + ['gadid %d' % PICK, 'expect Pick an icon', 'esc',
        'gadid %d' % GENERIC, 'gadid %d' % TICKALL, 'gadid 18', 'expect github.com/ChuckyGang/IconSwapGlow', 'esc', 'wclick 9 5'])
    assert c.snap(fix) == before
    shutil.rmtree(tmp)
print('guitest: all OK')
