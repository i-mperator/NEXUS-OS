"""Album, guest-generated music, and the same Home through multiple boots."""
from pathlib import Path
import tempfile
import time
import sys
from guest import Guest
sys.path.insert(0,'tools')
from home import versions
from mkhome import volume

def end(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def song(data):
    lines=data.decode('ascii').splitlines()
    assert len(lines)==18 and lines[0]=='NXM2'
    return int(lines[1]),bytes.fromhex(''.join(lines[2:]))

def save_settings(g,rev):
    g.key('f6')
    g.key('ctrl+s')
    g.expect(f'HOME commit={rev}\n')

polar=Path('build/os/polar.bin').read_bytes()
rain=Path('build/os/rain.bin').read_bytes()
assert len(polar)==len(rain)==256 and polar!=rain

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'songs.img'
    wav=Path(tmp)/'music.wav'
    path.write_bytes(volume({'polar.nxm':'precious','notes.txt':'draft'}))
    with Guest(disk=path,ram=16,wav=wav) as g:
        g.key('shift+f10')
        g.expect('TRACK rain bpm=128')
        g.key('shift+f11')
        g.expect('TRACK orbit bpm=104')
        g.key('shift+f11')
        g.expect('TRACK polar bpm=76')
        g.key('f8')
        g.key('a')
        g.expect('ALBUM on')
        g.cmd('music now',r'track polar\.nxm  album on')
        g.move(-405,180)
        time.sleep(.8)
        g.screenshot('build/os/album.png')
        save_settings(g,2)
        end(g)
    assert versions(path)['live'].files['desktop.cfg']==b'NXP2 0 0 1 40 1 polar 1'
    with Guest(disk=path,ram=16,wav=wav) as g:
        assert 'TRACK boot polar.nxm album=1' in g.log
        g.cmd('music list','music use rain  128 BPM')
        g.key('f8')
        g.key('s')
        g.cmd('cat polar.nxm','precious')
        g.key('ret')
        g.key('shift+f11')
        g.expect('save edits in F8')
        g.cmd('music now',r'track polar\.nxm  album off')
        g.key('ctrl+shift+s')
        g.key('ret')
        g.expect('HOME commit=3\n')
        save_settings(g,4)
        g.cmd('music use rain','TRACK rain bpm=128')
        g.key('f2')
        g.key('end')
        g.key('ret')
        g.expect(r'MUSIC loaded bpm=76 r3 bars=16 file=song1\.nxm')
        end(g)
    files=versions(path)['live'].files
    assert files['desktop.cfg']==b'NXP2 0 0 1 40 1 song1.nxm 0'
    assert files['polar.nxm']==b'precious' and files['notes.txt']==b'draft'
    bpm,edited=song(files['song1.nxm'])
    assert bpm==76 and sum((a^b).bit_count() for a,b in zip(edited,polar))==1
    with Guest(disk=path,ram=16) as g:
        assert 'TRACK boot song1.nxm album=0' in g.log
        g.cmd('music next','TRACK orbit bpm=104')
        g.cmd('music prev','TRACK rain bpm=128')
        g.cmd('music use song1.nxm','MUSIC loaded bpm=76 r3')
        g.cmd('music use orbit','TRACK orbit bpm=104')
        for k in ('f2','end','shift+ret','ctrl+d','ctrl+s'): g.key(k)
        g.expect('HOME commit=5\n')
        g.cmd('music now',r'track orbit\.nxm  album off')
        end(g)
    assert versions(path)['live'].files==files
    path.write_bytes(volume({}))
    with Guest(disk=path,ram=16) as g:
        g.key('f12')
        for _ in range(6): g.key('down')
        g.key('ret')
        g.expect('score 256 steps  bpm 128')
        g.cmd('music album','ALBUM on')
        g.key('s')
        g.expect('HOME commit=2\n')
        g.cmd('demo polar','score 256 steps  bpm 76')
        g.key('s')
        g.expect('HOME commit=3\n')
        end(g)
    files=versions(path)['live'].files
    assert song(files['rain.nxm'])==(128,rain)
    assert song(files['polar.nxm'])==(76,polar)
    print('PASS playlist: shortcuts, persistence, conflicts, custom score, two NEX songs match Wasm')
