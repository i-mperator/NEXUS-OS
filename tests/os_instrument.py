"""Exercise instruments inside a 16 MiB guest. No real audio devices."""
from pathlib import Path
import array
import math
import tempfile
import time
import wave
import zlib
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

instrument='''
fn draw(p:buf,k:u32,t:u32)->u32 {
    let v:u32=0;
    if t==0 {
        if chime(255) {return 1;}
        v=2;
    } else if (k&0x01000000)!=0 {
        if chime(16) || phrase(p,0) {return 1;}
        v=3;
    } else if (k&0x02000000)!=0 {
        let n:u32=(k>>26)&7;
        let m:u32=128>>n;
        if chime(0) || chime(256) {return 1;}
        if chime(m) {v=10+n;} else {v=20+n;}
        if chime(1) {return 1;}
        fill(p,20464,16,0);
        write(p,20464,m);
        write(p,20479,53);
        if !phrase(p,20464) {return 1;}
        fill(p,20464,16,0);
    }
    if v!=0 {fill(p,0,15360,v);}
    return 0;
}
'''
empty='NXM1\n097\n'+'00'*16+'\n'
def screen(g,expected,state='visible'):
    goal=zlib.crc32(bytes([expected])*15360)
    deadline=time.monotonic()+3
    while time.monotonic()<deadline:
        info=g.cmd('scene',r'frames=(\d+) (\w+) crc=([0-9A-F]{8})')
        if info[2]==state and int(info[3],16)==goal: return
        time.sleep(.045)
    raise AssertionError((expected,info[0],hex(goal)))

def poweroff(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

def tone(samples,freq):
    step=2*math.pi*freq/48000
    return math.hypot(*(sum(a*func(i*step) for i,a in enumerate(samples))
                         for func in (math.cos,math.sin)))/len(samples)

def run():
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/'instrument.img'
        wav=Path(tmp)/'instrument.wav'
        bad='fn draw(p:buf,k:u32,t:u32)->u32{if phrase(p,20465){return 1;}return 0;}'
        path.write_bytes(volume({'orbit.nxm':empty,'take1.nxm':'keep','play.nex':instrument,'bad.nex':bad,
            'solo.nex':'fn solo()->u32{if chime(1){return 1;}return 3;}'}))
        with Guest(disk=path,ram=16,wav=wav) as g:
            base=free(g)
            g.cmd('build solo.nex 0',r'result = 3\n')
            g.expect(r'EXIT pid=\d+ status=0')
            g.build_to_fault('bad.nex',0,'fault 6 in bad.elf')
            assert free(g)==base
            g.cmd('build play.nex 0','STAGE first pid=')
            screen(g,2)
            g.key('f9')
            g.expect('MUSIC stopped')
            g.key('2')
            screen(g,21)
            g.cmd('music 0','volume 0')
            g.key('f9')
            g.expect('MUSIC playing')
            g.key('4')
            screen(g,23)
            g.cmd('music 40','volume 40')
            g.key('b')
            screen(g,3,'background')
            g.key('ctrl+f12')
            g.key('1')
            screen(g,10)
            time.sleep(.4)
            g.cmd('music','underruns 0\n')
            g.key('q')
            g.expect('KILL pid=')
            assert free(g)==base
            poweroff(g)
        with wave.open(str(wav)) as f:
            assert f.getframerate()==48000 and f.getnchannels()==2
            data=array.array('h',f.readframes(f.getnframes()))
            left=data[::2]
            start=next(i for i,s in enumerate(left) if abs(s)>50)
            samples=left[start:start+4800]
            assert start>10000 and len(samples)==4800
            strength=tone(samples,392)
            assert strength>8*max(tone(samples,hz) for hz in [294,330,440,523,659,1319])
            assert strength>1.8*tone(data[1::2][start:start+4800],392)
        # With no audio hardware the keyboard, score capture and editor
        # still work. User edits in F8 must be protected on transfer.
        with Guest(disk=path,ram=16) as g:
            g.cmd('run play.elf','STAGE first pid=')
            g.key('8')
            screen(g,27)
            g.key('f8')
            g.key('ret')
            g.key('ctrl+f12')
            g.key('ctrl+s')
            g.expect('music: save edits')
            g.cmd('music now',r'track orbit.nxm')
            g.key('ctrl+z')
            g.expect(r'MUSIC restored orbit\.nxm')
            g.key('ctrl+f12')
            g.key('ctrl+s')
            g.expect('MUSIC take take2.nxm bpm=97')
            assert 'take2.nxm' not in versions(path)['live'].files
            g.key('ctrl+z')
            g.expect(r'MUSIC restored orbit\.nxm')
            g.cmd('music now',r'track orbit.nxm')
            g.key('ctrl+f12')
            g.key('ctrl+s')
            g.expect('MUSIC take take2.nxm bpm=97')
            g.key('ctrl+s')
            g.expect('HOME commit=')
            poweroff(g)
        files=versions(path)['live'].files
        assert files['take1.nxm']==b'keep' and files['orbit.nxm']==empty.encode()
        assert files['take2.nxm']==b'NXM1\n097\n01'+b'00'*14+b'35\n'
    print('PASS instrument: foreground, one chord/frame, 392 Hz stereo, pause, bar bounds, F8 undo and safe save')

if __name__=='__main__': run()
