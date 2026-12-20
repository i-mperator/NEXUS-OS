"""NXV1 transfer in both directions. No host audio device or user Home."""
from pathlib import Path
import struct
import subprocess
import tempfile
import time
import zlib
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

original=Path('build/home.nxv').read_bytes()
art=original[8:3152]
song=original[3152:3689]
assert song.startswith(b'NXM2\n090\n')
def seal(data):
    return data+struct.pack('<I',zlib.crc32(data))

def card(picture,track,text):
    message=text.encode()
    return seal(b'NXV1'+struct.pack('<HH',len(message),len(track))+picture+track+message)

def keys(seq):
    for k in seq.split():
        g.key(k)

def preview(file,image=art):
    colors=[image[i:i+3][::-1] for i in range(8,72,4)]
    def capture():
        assert g.screenshot('build/os/'+file+'.png')==(1024,768)
        rgb=Path(g.temp.name,'screen.ppm').read_bytes().split(b'\n',3)[3]
        return b''.join(rgb[((204+y)*1024+212)*3:((204+y)*1024+532)*3] for y in range(240))
    def frame(i):
        start=72+i*768
        return b''.join(b''.join(colors[c]*10 for c in image[a:a+32])*10
                        for a in range(start,start+768,32))
    expected=[frame(i) for i in range(4)]
    time.sleep(.12)
    visible=capture()
    if visible not in expected:
        # QMP can sample std VGA during the copy. Permit a second capture
        # only if the first consists entirely of two consecutive frames.
        def transition(a,b):
            cut=next(i for i,v in enumerate(visible) if a[i]!=v)
            return visible[cut:]==b[cut:]
        assert any(transition(a,b) or transition(b,a)
                   for a,b in zip(expected,expected[1:]+expected[:1])),file
        time.sleep(.045)
        assert capture() in expected,file

def shut():
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0
    assert 'PANIC' not in g.log and 'fault ' not in g.log,g.log[-800:]

def portable(data):
    js="""import {readFileSync} from 'node:fs'
import {readCard,writeCard} from './build/sdk/core/card.mjs'
const {art,track,caption}=readCard(readFileSync(0))
process.stdout.write(writeCard(art,track,caption))"""
    assert subprocess.check_output(['node','--input-type=module','-e',js],input=data,timeout=5)==data

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'letter.img'
    wav=Path(tmp)/'capture.wav'
    kept={'card1.nxv':b'keep','glass1.nxa':b'keep','take1.nxm':b'keep',
          'glass.nex':b'fn f()->u32{return 6123;}','haven':b'not a postcard','home.nxv':b'not ROM'}
    path.write_bytes(volume(kept))
    with Guest(ram=16,disk=path,wav=wav,rtc='2026-12-20T21:16:00') as g:
        g.move(-435,201)
        baseline=free(g)
        keys('ctrl+k g i f t ret')
        g.expect('CARD open=haven bpm=90 bars=16')
        preview('postcard')
        g.cmd('music now','track orbit.nxm')
        keys('s')
        g.expect('CARD saved=card2.nxv')
        keys('ret')
        g.expect('TRACK card=card2.nxv bpm=90 bars=16')
        preview('postcard-playing')
        keys('ret')
        g.expect('MUSIC stopped bpm=90')
        keys('b')
        g.expect('ART load=card2.nxv')
        g.expect('WALL pid=2')
        g.expect('STAGE first pid=2')
        g.cmd('music now','track card2.nxv  album off')
        keys('f6 ret')
        g.expect('HOME commit=3')
        keys('shift+esc')
        time.sleep(.34)
        g.cmd('music','music on  volume 40  bpm 90  underruns 0')
        keys('f6 left')
        g.expect('WALL pid=0')
        assert free(g)==baseline
        shut()
    files=versions(path)['live'].files
    assert files['card2.nxv']==original and all(files[n]==d for n,d in kept.items())
    assert files['desktop.cfg']==b'NXP3 0 0 1 40 1 card2.nxv 0 card2.nxv'
    with Guest(ram=16,disk=path,wav=wav,rtc='2026-12-20T21:16:00') as g:
        g.move(-435,201)
        g.expect('STAGE first pid=2')
        g.cmd('music now','track card2.nxv')
        time.sleep(.35)
        g.screenshot('build/os/postcard-wall.png')
        keys('f8 s')
        g.expect('HOME commit=4')
        keys('f8 c ret equal f2 g ret')
        g.expect('music: save edits in F8')
        g.cmd('music','bpm 94')
        # The edited image and unsaved F8 grid are captured by Ctrl+M.
        keys('ctrl+f12 r')
        time.sleep(.2)
        keys('ctrl+m')
        g.expect('CARD compose bpm=94 bars=1')
        keys('ctrl+spc g h b d t n ctrl+spc')
        # A second open cannot discard the pending caption.
        keys('ctrl+k g i f t ret ctrl+s')
        g.expect('CARD saved=card3.nxv bytes=3210 bpm=94 bars=1')
        keys('ctrl+f12 ctrl+s')
        g.expect('OFFER saved=glass2.nxa')
        keys('f8 z')
        g.expect('MUSIC restored take2.nxm')
        g.cmd('music','bpm 90')
        shut()
    files=versions(path)['live'].files
    assert files['card2.nxv']==original and files['take2.nxm']==song
    assert files['glass2.nxa']==art[:72]+bytes(768)+art[840:]
    assert files['card3.nxv']==card(files['glass2.nxa'],b'NXM1\n094\n01'+b'00'*15+b'\n','привет')
    portable(files['card3.nxv'])
    assert all(files[n]==d for n,d in kept.items())

    largest=card(art,song,'✓'*48)
    assert len(largest)==3837
    path.write_bytes(volume({'long.nxv':largest}))
    with Guest(ram=16,disk=path) as g:
        baseline=free(g)
        g.move(-435,201)
        keys('f2 ret')
        g.expect('CARD open=long.nxv bpm=90 bars=16 caption=144')
        preview('postcard-long')
        keys('r ctrl+c ctrl+v ret')
        g.expect('CARD saved=card1.nxv bytes=3837')
        g.cmd('write card1.nxv changed','saved revision')
        keys('e b ret')
        g.cmd('ps','0 active')
        g.cmd('music now','track orbit.nxm')
        keys('s')
        g.expect('CARD saved=card2.nxv bytes=3837')
        keys('e')
        g.expect('STAGE first pid=2')
        keys('ctrl+s')
        g.expect('OFFER saved=glass1.nxa')
        keys('q')
        g.expect('KILL pid=2')
        assert free(g)==baseline
        keys('f2 ret')
        g.expect('TRACK card=card2.nxv')
        keys('s')
        g.expect('HOME commit=6')
        shut()
    files=versions(path)['live'].files
    assert files['long.nxv']==files['card2.nxv']==largest
    assert files['glass1.nxa']==art and files['take1.nxm']==song
    assert files['card1.nxv']==b'changed'
    portable(files['card2.nxv'])

    # Invalid subformats with fresh checksums, malformed code points,
    # non-data content, and a damaged footer must all fail before display.
    bad=[b'',original[:-1],original[:-4]+bytes(4),b'NXV1'+bytes(4000),Path('build/os/fib.elf').read_bytes()]
    for at,v in [(3,48),(4,255),(7,255),(8,79),(19,11),(80,16),(3155,51),(3157,57),(3161,71),
                 (3689,0),(3689,10),(3689,0xc0),(3689,0x80)]:
        raw=bytearray(original[:-4])
        raw[at]=v
        bad.append(seal(bytes(raw)))
    bad.extend([card(art,song,c) for c in ['x'*49,'\ufeffhi','\x00','\n','☃']])
    invalid={f'bad{i}.nxv':v for i,v in enumerate(bad)}
    prefs=b'NXP3 1 0 1 25 0 bad4.nxv 0 bad4.nxv'
    path.write_bytes(volume({**invalid,'desktop.cfg':prefs}))
    with Guest(ram=16,disk=path,wav=wav) as g:
        assert 'PREFS theme=1' in g.log,g.log
        g.cmd('music','music on  volume 25  bpm 104')
        baseline=free(g)
        for name in invalid:
            g.cmd('card '+name,'cannot open postcard')
        keys('f2 home down down down down ret')
        g.expect('CARD invalid bad4.nxv')
        g.cmd('ps','0 active')
        assert 'EXEC pid=' not in g.log and free(g)==baseline
        shut()
    assert versions(path)['live'].files=={**invalid,'desktop.cfg':prefs}

    full=volume({f'file{i}':b'x' for i in range(32)})
    path.write_bytes(full)
    with Guest(ram=16,disk=path) as g:
        baseline=free(g)
        keys('f2 g s b')
        g.expect('STAGE first pid=2')
        g.cmd('music now','track haven')
        keys('f6 left')
        g.expect('WALL pid=0')
        assert free(g)==baseline
        shut()
    assert path.read_bytes()==full
    print('PASS NXV1: browser and OS byte round-trip, RGB, playback, fresh copies, edits, remount, full and corrupt disks')
