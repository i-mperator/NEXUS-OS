import re
from guest import Guest


def free(g):
    return int(g.cmd("mem",r"free (\d+) /").group(1))


with Guest(ram=16,cpu="qemu64") as g:
    baseline=free(g)
    g.cmd("run fib 30",r"fib = 832040")
    g.expect("EXIT pid=1 status=0")
    g.cmd("run fib 4294967296","usage")
    g.cmd("run fake","unknown program")
    g.cmd("run ticker 2","started #2")
    g.cmd("run stress 30","started #3")
    g.cmd("run fault","fault 6 in fault #4")
    g.cmd("run fault 1","bad pointer rejected")
    g.expect("EXIT pid=5 status=0")
    g.cmd("ps","#2 ticker")
    g.cmd("kill 2","stopped #2")
    if "EXIT pid=3" not in g.log:
        g.expect("EXIT pid=3.*preempt=([1-9][0-9]*)")
    assert re.search(r'EXIT pid=3.*preempt=[1-9]',g.log)
    assert free(g)==baseline
    g.cmd("run ticker 1","timer done")
    g.expect("EXIT pid=6 status=0")
    assert free(g)==baseline
    g.cmd("off","POWER OFF")
    assert g.p.wait(timeout=4)==0
    print("PASS 16 MiB, user NEX, tick preemption, sleep, fault recovery, reclamation")

with Guest(ram=64) as g:
    baseline=free(g)
    for i in range(16):
        g.cmd("run ticker 60",f"started #{i+1} ")
    g.cmd("run fib 16","task table full")
    for i in reversed(range(16)):
        g.cmd(f"kill {i+1}",f"stopped #{i+1}")
    assert free(g)==baseline
    g.cmd("run fib 47","fib = 2971215073")
    print("PASS 64 MiB, 16 simultaneous tasks, table limit, reuse")
