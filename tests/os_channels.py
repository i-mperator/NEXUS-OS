"""Synchronous data transfer, compiler handoff, shutdown and task-slot reuse."""
from pathlib import Path
import re
import subprocess
import tempfile
import time
from guest import Guest
from os_live import free
from mkhome import volume
from home import versions

client='''
fn item(i:u32)->u32 {
    if i==0 {return 0;}
    if i==1 {return 0xffffffff;}
    if i==2 {return 0x80000000;}
    return i*0x7f4a7c15+33;
}
fn client(n:u32)->u32 {
    if peer()==0 {return 4;}
    let sum:u32=0;
    for i in 0..n {
        let v:u32=item(i);
        if !send(v) {return 5;}
        let reply:u32=recv_or(123);
        if reply!=(v^0x44) {return 6;}
        sum=sum+reply;
    }
    return sum;
}
'''
server='''
fn server(n:u32)->u32 {
    let v:u32=0;
    for i in 0..n {
        v=recv_or(112);
        if !send(v^0x44) {return 7;}
    }
    return v;
}
'''
files={'client.nex':client,'server.nex':server,
       'rx.nex':'fn rx(n:u32)->u32{return recv_or(n);}',
       'tx.nex':'fn tx(n:u32)->u32{if send(n){return 893;}return 892;}',
       'old.nex':'fn send()->u32{return 12;}fn peer(a:u32)->u32{return a+send();}',
       'bad.nex':'fn bad()->u32 {return send(0);}',
       'slow.nex':'fn slow(n:u32)->u32{while true{}return 99;}',
       'index.nex':'''fn draw(p:buf,k:u32,t:u32)->u32{
           write(p,recv_or(0),11);return read(p,0);
       }'''}
def item(i):
    if i<3: return [0,0xffffffff,0x80000000][i]
    return (i*0x7f4a7c15+33)&0xffffffff

def exit_pid(g,start,pid):
    pattern=rf'EXIT pid={pid} status=0 .*tsc=\d+\n'
    if not re.search(pattern,g.log[start:g.pos]):
        g.expect(pattern,timeout=12)

def check(g,line,expect,transfers,mismatch=False,pages=None):
    start=g.pos
    g.cmd('pair '+line,r'PAIR ready=\d+,\d+\n')
    pids=re.findall(r'EXEC pid=(\d+) name=',g.log[start:g.pos])
    assert len(pids)==2+line.count('.nex')+line.count('@'),(pids,line)
    for pid in pids: exit_pid(g,start,pid)
    assert free(g)==(base if pages is None else pages),g.log[-700:]
    section=g.log[start:g.pos]
    assert sorted(map(int,re.findall(r'result = (\d+)\n',section)))==sorted(expect),section[-900:]
    counts=re.search(r'PAIR closed=\d+,\d+ sent=(\d+),(\d+)\n',section)
    assert counts and sorted(map(int,counts.groups()))==sorted(transfers),section[-900:]
    assert ('PAIR mismatch=' in section)==mismatch
    assert 'fault ' not in section

def state(g,pid,expected):
    for _ in range(20):
        status=g.cmd('ps '+pid,rf'#{pid} \S+  (\w+)  \d+ KiB  (\d+) slices')
        if status[1]==expected: return int(status[2])
        time.sleep(.025)
    raise AssertionError(g.log[-500:])

def stop(g,pid):
    g.cmd('kill '+pid,f'stopped #{pid}\n')

def shut(g):
    g.cmd('off','POWER OFF')
    assert g.p.wait(timeout=4)==0

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'pair.img'
    path.write_bytes(volume(files))
    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for x,y in [(7,11),(0,-1),(-1,1),(2147483648,0)]:
            data=subprocess.check_output(['./build/sdk/nexc','build/sdk/examples/ask.nex','--pair','build/sdk/examples/reply.nex',
                                          str(x),str(y)],text=True,timeout=8)
            host=[int(s) for s in re.findall(r' = (\d+)\n',data)]
            assert host==[(x*7+y)&0xffffffff,(x*7)&0xffffffff] and 'sent 1 / 1' in data
            check(g,f'@ask @reply {x} {y}',host,[1,1])
        g.cmd('pair','no channels')
        g.cmd('pair rx.nex','usage: pair')
        g.cmd('pair rx.nex not-there','cannot launch second program')
        assert free(g)==base
        check(g,'client.nex server.nex 1024 1024',
              [sum(item(i)^68 for i in range(1024))&0xffffffff,item(1023)],[1024,1024])
        check(g,'server.nex client.nex 3 3',[sum(item(i)^68 for i in range(3))&0xffffffff,item(2)],[3,3])
        check(g,'tx.nex tx.nex 44 55',[892,892],[0,0],True)
        check(g,'rx.nex rx.nex 135 246',[135,246],[0,0],True)
        check(g,'rx.nex tx.nex 135 -1',[4294967295,893],[1,0])
        check(g,'tx.nex rx.nex 0 135',[0,893],[1,0])
        shut(g)
    assert versions(path)['live'].files=={k:v.encode() for k,v in files.items()}

    with Guest(ram=16,vga='none',disk=path) as g:
        base=free(g)
        for key in ['rx','tx','old','slow']:
            g.cmd('build '+key+'.nex',f'built {key}.elf')
            g.expect(r'EXIT pid=\d+ status=0')
        for tool,expected in [('rx',99),('tx',892),('old',111)]:
            g.cmd(f'run {tool}.elf 99',f'result = {expected}\n')
            g.expect(r'EXIT pid=\d+ status=0')
        check(g,'rx.elf tx.nex 0 123',[123,893],[1,0])
        check(g,'rx.nex tx.elf 0 733',[733,893],[1,0])
        check(g,'tx.elf rx.elf 255 0',[255,893],[1,0])

        # Malformed source must not start its already-loaded peer.
        begin=g.pos
        g.cmd('pair rx.elf bad.nex 0 0',r'PAIR cancelled=\d+,\d+\n')
        assert free(g)==base
        assert 'result =' not in g.log[begin:g.pos]
        for tool,word,expected in [('rx','recv',278),('tx','send',892)]:
            start=g.pos
            sleeper,waiter=g.cmd('pair ticker '+tool+'.elf 60 278',r'PAIR ready=(\d+),(\d+)\n').groups()
            n=state(g,waiter,word)
            g.cmd('pair',r'sent 0 / 0')
            time.sleep(.09)
            assert state(g,waiter,word)==n
            g.cmd('pause '+waiter,'paused #'+waiter)
            stop(g,sleeper)
            # Reuse the freed slot before resuming the waiter. The old
            # link is already gone, including from the surviving endpoint.
            other=g.cmd('run ticker 60',r'started #(\d+) ')[1]
            g.cmd('pair','no channels')
            assert state(g,waiter,'paused')==n
            g.cmd('resume '+waiter,'resumed #'+waiter)
            g.expect(f'result = {expected}\n')
            exit_pid(g,start,waiter)
            stop(g,other)
            assert free(g)==base
        start=g.pos
        waiter,dead=g.cmd('pair rx.elf fault 678 0',r'PAIR ready=(\d+),(\d+)\n').groups()
        exit_pid(g,start,waiter)
        assert f'fault 6 in fault #{dead} at' in g.log[start:g.pos]
        assert 'result = 678\n' in g.log[start:g.pos]
        assert free(g)==base
        # A blocked reader can be killed while its partner keeps running.
        worker,waiter=g.cmd('pair slow.elf rx.elf',r'PAIR ready=(\d+),(\d+)\n').groups()
        state(g,waiter,'recv')
        stop(g,waiter)
        g.cmd('pair','no channels')
        state(g,worker,'ready')
        stop(g,worker)
        assert free(g)==base
        # Fill all sixteen slots with independent waiting pairs. Two
        # opposite directions must not rendezvous across channel boundaries.
        groups=[]
        for i in range(8):
            tool='rx' if i%2==0 else 'tx'
            word='recv' if i%2==0 else 'send'
            sleeper,waiter=g.cmd(f'pair ticker {tool}.elf 60 {700+i}',r'PAIR ready=(\d+),(\d+)\n').groups()
            n=state(g,waiter,word)
            groups.append((sleeper,waiter,n,word,700+i if i%2==0 else 892))
        g.cmd('ps','16 active')
        for idx in [3,0,6,2,7,5,1,4]:
            sleeper,waiter,n,word,expected=groups[idx]
            assert state(g,waiter,word)==n
            start=g.pos
            stop(g,sleeper)
            exit_pid(g,start,waiter)
            assert f'result = {expected}\n' in g.log[start:g.pos]
        assert free(g)==base
        # Four active pairs use the same code and task slots with
        # different inputs. Check every received value and both exits per pair.
        start=g.pos
        g.send(''.join(f'pair rx.elf tx.elf 0 {900+i}\n' for i in range(4)))
        ready=[g.expect(r'PAIR ready=(\d+),(\d+)\n').groups() for _ in range(4)]
        for a,b in ready:
            exit_pid(g,start,a)
            exit_pid(g,start,b)
        assert sorted(map(int,re.findall(r'result = (\d+)\n',g.log[start:g.pos])))==[893]*4+[900,901,902,903]
        assert free(g)==base
        # Each compiler gives its own slot to its successor.
        ids=[g.cmd('run ticker 60',r'started #(\d+) ')[1] for _ in range(14)]
        taken=free(g)
        check(g,'rx.nex tx.nex 7 211',[211,893],[1,0],pages=taken)
        check(g,'@ask @reply 7 11',[60,49],[1,1],pages=taken)
        g.cmd('pair rx.nex bad.nex',r'PAIR cancelled=\d+,\d+\n')
        assert free(g)==taken
        ids.append(g.cmd('run ticker 60',r'started #(\d+) ')[1])
        g.cmd('pair rx.elf tx.elf','task table full')
        for pid in ids: stop(g,pid)
        assert free(g)==base
        shut(g)
    # A received word used as a byte offset cannot include ABI flag bits.
    with Guest(ram=16,disk=path) as g:
        base=free(g)
        check(g,'index.nex tx.elf 0 0',[893],[1,0])
        shut(g)
    print('PASS channels: 1024 round trips, immediate and blocked delivery, cancellation, reuse and full table')
