"""Desktop playback, mute, persisted options, and safe defaults on old volumes."""
import array
from pathlib import Path
import tempfile
import time
import subprocess
import sys
import wave
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume
from home import versions

def off(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'song.img'
    wav=Path(tmp)/'sound.wav'
    subprocess.run(['python3','tools/mkhome.py',str(path)],check=True)
    with Guest(disk=path,wav=wav) as g:
        assert 'MUSIC playing bpm=104' in g.log
        g.key('f10')
        g.expect('MUSIC volume=35')
        g.key('f11')
        g.expect('MUSIC volume=40')
        g.move(412-512,18-384)
        g.click()
        g.expect('MUSIC stopped')
        g.key('f9')
        g.expect('MUSIC playing')
        g.move(595-412,0)
        g.click()
        g.cmd('music','music on  volume 50')
        g.cmd('music 101','usage: music')
        g.cmd('music 0','music on  volume 0')
        time.sleep(.8)
        g.cmd('music 35','music on  volume 35')
        g.key('f6')
        g.key('right')
        g.key('r')
        g.key('a')
        g.key('m')
        g.cmd('music','music on  volume 35')
        time.sleep(.35)
        g.screenshot('build/os/preferences.png')
        g.key('ctrl+s')
        g.expect('HOME commit=2')
        off(g)
    assert versions(path)['live'].files['desktop.cfg']==b'NXP1 1 1 0 35 0'
    with wave.open(str(wav)) as f:
        data=array.array('h',f.readframes(f.getnframes()))
        assert max(data)>500
        # A half-second of exact zeros between two passages.
        a=data.tobytes()
        where=a.find(bytes(96000))
        assert where>0 and any(a[where+96000:])
    with Guest(disk=path,wav=wav) as g:
        assert 'PREFS theme=1 ru=1 autoplay=0 meters=0' in g.log
        assert 'MUSIC playing' not in g.log
        g.cmd('music','music off  volume 35')
        g.key('f9')
        g.expect('MUSIC playing')
        off(g)
    # A user file with a reserved name never gets overwritten as a preference.
    path.write_bytes(volume({'desktop.cfg':'This is my file'}))
    with Guest(disk=path) as g:
        assert 'PREFS invalid' in g.log
        g.key('f6')
        g.key('ctrl+s')
        g.cmd('music','music offline  volume 40')
        g.cmd('cat desktop.cfg','This is my file')
        off(g)
    assert path.read_bytes()==volume({'desktop.cfg':'This is my file'})
    print('PASS desktop: mini player, true mute, volume, autostart, saved theme, fallback')
