"""Desktop clock placement, hidden and automatic modes, and preference bounds."""
from pathlib import Path
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

ink=bytes.fromhex('f3f5fb')
def stop():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def screenshot(name):
    time.sleep(.16)
    assert g.screenshot('build/os/'+name+'.png')==(1024,768)
    return Path(g.temp.name,'screen.ppm').read_bytes().split(b'\n',3)[3]

def hits(data,x,y):
    # Compare opaque glyph interiors rather than anti-aliased margins.
    return {(u,v) for v in range(-58,57) for u in range(-109,110)
            if data.startswith(ink,3*((y+v)*1024+x+u))}

def check(name,x,y):
    # QMP can acknowledge a key while the previous window is still on
    # screen. Wait for the rendered glyphs without resending the keys.
    deadline=time.monotonic()+3
    while True:
        data=screenshot(name)
        missing=ref-hits(data,x,y)
        if not missing:
            return data
        if time.monotonic()>=deadline:
            raise AssertionError(f'{name}: missing {len(missing)} glyph pixels at {x},{y}')

def keys(seq):
    for k in seq.split():
        g.key(k)

def boot():
    return Guest(ram=16,disk=disk,rtc='2026-12-20T21:16:00')

def stored():
    return versions(disk)['live'].files['desktop.cfg']

with tempfile.TemporaryDirectory() as work:
    disk=Path(work)/'clock.img'
    disk.write_bytes(volume({}))
    with boot() as g:
        original=screenshot('clock-default')
        ref=hits(original,782,299)
        assert len(ref)>1200,len(ref)
        g.move(782-512,299-384)
        g.button(True)
        g.move(202-782,205-299)
        g.button(False)
        g.move(-126,409)
        placed=check('clock-bright',202,205)
        assert not hits(placed,782,299)
        assert 'desktop.cfg' not in versions(disk)['live'].files
        keys('f6 ret')
        g.expect('HOME commit=2')
        stop()
    assert stored()==b'NXP4 0 0 1 40 1 - 0 - 202 205',stored()
    with boot() as g:
        check('clock-remount',202,205)
        keys('f6 shift+up shift+right esc')
        check('clock-keyboard',226,181)
        keys('f6 c esc')
        hidden=screenshot('clock-off')
        assert not hits(hidden,226,181) and not hits(hidden,782,299)
        assert hidden[:1024*36*3]==original[:1024*36*3]
        keys('f6 s')
        g.expect('HOME commit=3')
        stop()
    assert stored()==b'NXP4 0 0 1 40 1 - 0 - 0 0'
    with boot() as g:
        assert screenshot('clock-off-boot')==hidden
        keys('f6 0 s')
        g.expect('HOME commit=4')
        stop()
    assert stored()==b'NXP1 0 0 1 40 1'
    with boot() as g:
        base=free(g)
        g.move(-435,201)
        keys('f2 g b')
        g.expect('STAGE first pid=2')
        samples=[check('clock-auto-'+str(i),222,553) for i in range(5)]
        assert len(set(samples))>=3
        assert all(not hits(data,782,299) for data in samples)
        keys('f6 shift+right s')
        g.expect('HOME commit=5')
        stop()
    assert stored()==b'NXP4 0 0 1 40 1 haven 0 haven 246 553',stored()
    with boot() as g:
        g.expect('STAGE first pid=2')
        check('clock-custom',246,553)
        keys('f6 left 0 esc')
        check('clock-reset',782,299)
        assert free(g)==base
        stop()
    for pos in ('-1 312','0 250','4294967295 9','222 900','512 200 x','513'):
        raw=volume({'desktop.cfg':'NXP4 1 1 0 70 0 - 0 - '+pos})
        disk.write_bytes(raw)
        with boot() as g:
            assert 'PREFS invalid' in g.log
            keys('f6 ret')
            stop()
        assert disk.read_bytes()==raw
print('PASS clock: stable four-frame fit, drag, keyboard, reset, hidden, saved coordinates and invalid settings')
