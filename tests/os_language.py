"""Cross-check a deterministic NEX corpus on x86 guest, C11 and Wasm."""
from pathlib import Path
import argparse
import json
import random
import shutil
import subprocess
import sys
import tempfile
from guest import Guest
sys.path.insert(0,'tools')
from mkhome import volume

args=argparse.ArgumentParser()
args.add_argument('--seed',type=int,default=1427)
args.add_argument('--rounds',type=int,default=1)
options=args.parse_args()
rng=random.Random(options.seed)
tests=[
'''fn odd(n:u32)->bool {return n%2!=0;}
fn choose(p:bool,x:u32,y:u32)->u32 {if !p {return y;} return x;}
fn test(n:u32)->u32 {
    return choose(odd(n) && n>3 || n==2,choose(odd(n+1),n+1,n-1),~n/3);
}''',
'''fn sum(a:u32,b:u32,c:u32,d:u32,e:u32,f:u32)->u32 {
    d=d+e; a=a+b*c; f=f^0xa5;
    return a+2*b+3*c+4*d+5*e+6*f;
}
fn test(n:u32)->u32 {return sum(n,2,sum(1,2,3,4,5,6),n*3,n+1,n-1);}''',
'''fn count(n:u32)->u32 {return n%13;}
fn test(n:u32)->u32 {
    let a:u32=0;
    for i in 1..count(n) {
        let q:u32=i+1;
        for j in i..i+5 { a=a+q*j; }
        n=91;
    }
    for k in 0xffffffff..1 {a=0;}
    for i in 0xfffffffe..0xffffffff { a=a+i; }
    return a+n;
}''',
'''fn never()->bool {while true {} return false;}
fn test(n:u32)->u32 {
    if true ? false : never() {return 0;}
    if false ? never() : n>0 {return n+1;}
    if false && never() {return 1;}
    if !false || never() {return n;}
    return 17;
}''',
'''const Mask:u32 = 1_024>900 ? 0b1101_0101 : 0xFF_00;
const Min:i32 = false ? 0 : -2_147_483_648;
fn test(n:u32)->u32 {
    let pick:bool=n==0 || n==1 ? n==1 : (n & Mask)==0;
    let dx:i32=pick ? Min : n==2 ? -7 : i32(n);
    return (n==5 ? n+1 : pick ? u32(dx) : n^Mask)+(n<8 ? 4 : 20);
}''',
'''fn f(x:u32)->bool {return x>=0xf0000000;}
fn test(n:u32)->u32 {
    if !f(n) && n!=0 {return (n/(17))%7;}
    return 0xffffffff/(0xffffffff);
}''',
# Locals on both sides of the short-displacement boundary. Slot 63 is
# the last valid stack slot. The count includes the function argument.
'fn test(n:u32)->u32 {'+''.join(f'let a{i}:u32=n+{i};' for i in range(1,64))+
    'a63=a32*a31; return ((a31+a32)<<a63)^(a63-a1);}',
'''fn test(n:u32)->u32 {
    let v:u32=n+127+128+0xffffff80+0xffffff7f;
    if !(v<0xffffffff) {return v/0xffffffff;}
    if (v&0x80000000)==0 {return (v>>32)^(n<<63)^(n*0xffffffff);}
    return (n/0x80000000)+(n%0x80000000)+(n/(1))+(n%1);
}''',
'''fn test(n:u32)->u32 {
    let a:bool=!(n>0);
    let b:bool=!!(n<=0x80000000);
    if b && !a || (a && b) {return n*0xffffff80+0x80000000;}
    return ((n*0xffff0000)/32768)%65536;
}''',
'''const Width:u32=4;
const Last:u32=0xffffffff*0xffffffff + Width*3/(Width-1);
const Flag:bool=!(Last!=5) && (0-1)>Last || false;
const Mask:u32=~(1<<33);
fn test(n:u32)->u32 {
    let v:u32=n;
    for i in 1..n%15+1 {
        if i==1 { continue; } else if i>7 { break; }
        if i==2 { continue; } else if i==6 { break; }
        let j:u32=0;
        while j<Last {
            j=j+1;
            if j==1 {continue;}
            if j>3 {break;} else if Flag {v=v+i*j;}
        }
        v=v+1;
    }
    return v+Last/Width+(Mask&7);
}''',
'''const Mix:u32=(((0xabcdef38 | 5) & (0-1)) ^ 0x499) >> 35;
const Check:bool=Mix<=0xffffffff && Mix>=1 && (0<1 || false);
fn test(n:u32)->u32 {
    let i:u32=0;
    while true {
        i=i+1;
        if i<2 {continue;}
        for k in 0..5 {if k!=4 {if Check {continue;}} n=n+Mix;}
        if i>=3 {break;}
        if Check {continue;}
        n=n+1;
    }
    return n;
}''',
'''fn break(const:u32)->u32 {let continue:u32=const;continue=continue+1;return continue;}
fn test(n:u32)->u32 {return break(n);}''',
''.join(f'const V{i}:u32={i+1};' for i in range(64))+
    'fn test(n:u32)->u32 {for j in 0xfffffffe..0xffffffff{continue;} return n/V63+V0;}',
'fn test(n:u32)->u32{let v:u32=0;'+('while true {'*20)+'v=n;'+('break;}'*20)+'return v;}'

]
# A second Home keeps the original fixed and generated corpus intact. Each
# successful program needs two slots, one for source and one for the ELF.
matches=[
'''const Top:u32=0xffff_ffff;
const Low:i32=match(2*2){4=>-2_147_483_648,_=>0};
const Check:bool=match(Low){0=>false,_=>true};
fn test(n:u32)->u32 {
    let v:i32=match(i32(n)){0=>9,-1=>Low,Low=>-8,_=>i32(n)+2,};
    let flag:bool=match(n){1=>Check,Top=>false,_=>n<3};
    return u32(v)+(flag ? 1 : 2);
}''',
'''fn fail()->u32 {while true {} return 0;}
fn test(n:u32)->u32 {
    return match(n&3){
        0=>match(n>>1){0=>77,16=>div_or(n,2,0),_=>1},
        1=>match(n^1){0=>42,4=>3,_=>n},
        2=>n+2,
        3=>~n,
        _=>fail()
    };
}''',
'''fn match(n:u32)->u32 {return n+1;}
fn test(match:u32)->u32 {return match(match);}''',
'fn test(n:u32)->u32{return match(n){'+
    ''.join(f'{i}=>{i+1},' for i in range(16))+'_=>100};}',
'''fn test(n:u32)->u32 {
    return match(n){
        0b0=>11,0b10=>12,127=>14,128=>15,0x80000000=>17,
        0xffffff80=>18,0xffffffff=>19,_=>n^0xff
    };
}''',
]
bad=[
 ('fn f(n:u32)->u32{return match(n){1=>2,0b1=>3,_=>0};}','duplicate match label'),
 ('fn f(n:u32)->u32{return match(n){n=>1,_=>0};}','unknown constant'),
 ('fn f(n:u32)->u32{return match(n){-1=>1,_=>0};}','match label type'),
 ('fn f(n:i32)->u32{return match(n){0x80000000=>1,_=>0};}','match label type'),
 ('fn f()->u32{return match(false){0=>1,_=>0};}','match needs an integer'),
 ('fn f()->u32{return match(1){_=>0};}','match needs an integer label'),
 ('fn f()->u32{return match(1){0=>1,};}','match needs a final _ arm'),
 ('fn f()->u32{return match(1){1=>2,_=>true};}','match arm type'),
 ('fn f()->i32{return match(1){0=>0xffffffff,_=>-1};}','match arm type'),
 ('fn f(n:u32)->i32{return match(n){0=>n,_=>-1};}','match arm type'),
 ('fn f(p:buf)->buf{return match(1){1=>p,_=>p};}','match arm type'),
 ('fn f(n:u32)->u32{return match(n){'+
    ''.join(f'{i}=>{i},' for i in range(17))+'_=>1};}','16 labels'),
 ('const N:u32=match(0){0=>1,_=>false};fn f()->u32{return N;}','match arm type'),
 ('fn f()->u32{return 1 ? 2 : 3;}','expected bool'),
 ('fn f()->u32{return true ? 1 : false;}','choice needs'),
 ('fn f(x:u32)->i32{return false ? x : -1;}','choice needs'),
 ('fn f(p:buf)->u32{let q:buf=true ? p : p;return 0;}','choice needs'),
 ('const N:bool=true ? false : 0; fn f()->bool{return N;}','choice needs'),
 ('fn f()->u32{return 7/(true ? 1 : 2);}','divisor'),
 ('fn f()->u32{return 0b1'+'0'*32+';}','outside u32'),
 *[('fn f()->u32{return '+n+';}','invalid integer literal')
   for n in ('0b','0b2','0b10_2','0b_01','0b1__1','0x_1','0x0_g','1_','1__0')],
 ('fn f()->u32{return 1/0;}','divisor'),
 ('fn f(n:u32)->u32{return n/(n+1);}','divisor'),
 ('fn f(n:u32)->u32{for i in 0..n {i=0;}return n;}','read-only'),
 ('fn f()->u32{return f();}','unknown function'),
 ('fn f()->u32{return 1;} fn f()->u32{return 2;}','duplicate function'),
 ('fn f(a:bool)->u32{return 2;} fn g()->u32{return f(1);}','expected bool'),
 ('fn f()->u32{if 1 && true {}return 0;}','expected bool'),
 ('fn f()->u32{for i in 1..4 {}return i;}','unknown variable'),
 ('fn f()->u32{let x:u32=~false;return x;}','expected u32'),
 ('fn f()->u32{let z:u32='+('('*45)+'1'+(')'*45)+';return z;}','nesting limit'),
 ('fn f()->u32{let z:u32=0;'+'z=z+1;'*960+'return z;}','output larger'),
 ('fn f(n:u32)->u32{'+''.join(f'let v{i}:u32=n;' for i in range(64))+'return n;}','64 variables'),
 ('fn f(n:u32)->u32{return n/(0xffffffff*1);}','divisor'),
 ('fn f(n:u32)->u32{return n/~0;}','divisor'),
 ('const x:u32=3; const x:bool=true; fn f()->u32{return 0;}','duplicate constant'),
 ('const x:u32=y+1; const y:u32=1; fn f()->u32{return 1;}','unknown constant'),
 ('const x:bool=1; fn f()->u32{return 1;}','expected bool'),
 ('const x:u32=7/(3-3); fn f()->u32{return 1;}','zero divisor'),
 ('const p:buf=0; fn f()->u32{return 1;}','type buf'),
 ('const q:u32=read(p,0); fn f()->u32{return 1;}','memory is unavailable'),
 ('const k:u32=h(1); fn f()->u32{return 1;}','function calls'),
 ('const x:u32=1; fn f(x:u32)->u32{return 1;}','duplicate variable'),
 ('const x:u32=1; fn f()->u32{x=0;return x;}','constant is read-only'),
 ('fn h()->u32{return 1;} const x:u32=2;','before functions'),
 ('fn f()->u32{if true {break;} return 1;}','enclosing loop'),
 ('fn f()->u32{continue; return 0;}','enclosing loop'),
 ('fn f()->u32{while true {break; return 2;} return 0;}','unreachable'),
 (''.join(f'const V{i}:u32=1;' for i in range(65))+'fn f()->u32{return 1;}','64 constants'),
]
def expression(depth):
    if not depth or rng.randrange(6)==0:
        return rng.choice(['n','0','1','0xffffffff',hex(rng.getrandbits(32))])
    op=rng.choice(['+','-','*','/','%','&','|','^','<<','>>','~','call','choice'])
    a=expression(depth-1)
    if op=='~': return '(~'+a+')'
    b=str(rng.randint(1,131)) if op in ('/','%') else expression(depth-1)
    if op=='choice': return '((n&'+str(1<<rng.randrange(8))+')==0?'+a+':'+b+')'
    if op=='call': return 'combine('+a+','+b+')'
    return '('+a+op+b+')'

def generated():
    return ('fn combine(x:u32,y:u32)->u32 {if x<=y {return x*y+1;} return (y^x)>>x;}'
            'fn test(n:u32)->u32 {return '+expression(5)+';}')

host="""
import {readFileSync} from 'node:fs'
import {parse} from './build/sdk/core/frontend.mjs'
import {emitC,emitWasm} from './build/sdk/core/emit.mjs'
const {texts,values}=JSON.parse(readFileSync(0,'utf8'))
console.log(JSON.stringify(texts.map(s=>{
    const f=parse(s)
    const {test}=new WebAssembly.Instance(new WebAssembly.Module(emitWasm(f))).exports
    return {results:values.map(n=>test(n)>>>0), c:emitC(f)}
})))
"""

def bases(g):
    return int(g.cmd('mem',r'free (\d+) /').group(1))

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/'test.img'
    image=Path(tmp)/'os.img'
    shutil.copyfile('build/os.img',image)
    for batch in range(options.rounds+1):
        texts=matches if not batch else tests.copy() if batch==1 else []
        if batch:
            texts.extend(generated() for _ in range(min(8,16-len(texts))))
        values=[0,1,2,5,31,32,63,0x80000000,0xffffffff,rng.getrandbits(32)]
        info=json.loads(subprocess.check_output(['node','--input-type=module','-e',host],
                        input=json.dumps(dict(texts=texts,values=values)),text=True))
        c=Path(tmp)/'compare.c'
        binary=Path(tmp)/'compare'
        for case in info:
            checks=''.join('if(nex_test(%du)!=%du)return 1;'%(n,v) for n,v in zip(values,case['results']))
            c.write_text(case['c']+'int main(void){'+checks+'return 0;}')
            subprocess.run(['gcc','-O2','-std=c11',c,'-o',binary],check=True)
            subprocess.run([binary],check=True,timeout=2)
        path.write_bytes(volume({f'p{i}.nex':s for i,s in enumerate(texts)}))
        with Guest(image=image,disk=path,vga='none',ram=16) as g:
            base=bases(g)
            for i,case in enumerate(info):
                try:
                    g.cmd(f'build p{i}.nex',f'built p{i}.elf')
                    g.expect(r'EXIT pid=\d+ status=0')
                    for n,v in zip(values,case['results']):
                        g.cmd(f'run p{i}.elf {n}',f'result = {v}\\n')
                        g.expect(r'EXIT pid=\d+ status=0')
                    assert bases(g)==base
                except AssertionError:
                    print('Failed program',i,texts[i],flush=True)
                    raise
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
        print(f"PASS native/C/Wasm: {len(values)*len(texts)} inputs, batch {batch+1}, seed {options.seed}",flush=True)
    # Each temporary Home has a finite number of file slots.
    for offset in range(0,len(bad),24):
        rejected=bad[offset:offset+24]
        path.write_bytes(volume({f'e{i}.nex':s for i,(s,_) in enumerate(rejected)}))
        with Guest(image=image,disk=path,vga='none',ram=16) as g:
            base=bases(g)
            for i,(_,expected) in enumerate(rejected):
                g.cmd(f'build e{i}.nex',expected)
                g.expect(r'EXIT pid=\d+ status=1')
                assert bases(g)==base
            g.cmd('off','POWER OFF')
            g.p.wait(timeout=4)
    print(f'PASS native diagnostics: {len(bad)} rejected programs and all pages recovered')
