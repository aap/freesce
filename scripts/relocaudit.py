#!/usr/bin/env python3
"""relocaudit.py <refobj> <oursrc> [cc-args...] -- semantic audit of one member.

memberdiff.py scores byte-similarity; a plausible "texture" score can
still hide a semantic bug (the sifcmd.o post-reboot hang: sceSifInitCmd
scored 0.58 while its cold branch was MISSING a sceSifSendCmd call and
carried two extra sceSifSetReg writes).  This tool checks exactly the
signals register allocation and scheduling can NEVER change:

  - per-function RELOCATION multiset: which named symbols (calls,
    globals) the function references, and how many times;
  - per-function section-relative relocation multiset (statics/rodata),
    compared with addends since the data sections are byte-verified;
  - per-function BRANCH-op counts, branch-likely folded into the plain
    form (a documented texture class), as a weaker structural signal.

A function that matches on all three can still be subtly wrong, but it
cannot be missing a call, touching a different global, or carrying a
different amount of control flow.  Exit status 1 iff any STRONG
(named-reloc) mismatch is found.
"""
import os, re, subprocess, sys, tempfile
from collections import Counter

CC = os.environ.get("KERNL_CC", "/usr/local/freesce/ee/gcc/bin/ee-gcc")
OBJDUMP = "/usr/local/freesce/ee/gcc/bin/ee-objdump"
CFLAGS = ["-O2", "-G0", "-mno-abicalls"]

BRANCHES = {'b', 'beq', 'bne', 'beql', 'bnel', 'beqz', 'bnez', 'beqzl',
            'bnezl', 'bgez', 'bgtz', 'blez', 'bltz', 'bgezl', 'bgtzl',
            'blezl', 'bltzl', 'bc1f', 'bc1t', 'bc1fl', 'bc1tl',
            'j', 'jr', 'jal', 'jalr', 'bgezal', 'bltzal'}

def fold(op):
    # branch-likely vs plain is a scheduling choice (documented texture)
    if op.endswith('l') and op[:-1] in BRANCHES:
        return op[:-1]
    return op

def symtable(f):
    out = subprocess.run(["readelf", "-Ws", f], capture_output=True,
                         text=True).stdout
    t = {}
    for line in out.splitlines():
        p = line.split()
        if len(p) < 8 or not re.match(r'^[0-9]+:$', p[0]):
            continue
        if p[3] != 'FUNC' or p[7] in t:
            continue
        t[p[7]] = int(p[1], 16)
    return t

def funcinfo(f):
    """{name: (Counter(named relocs), Counter(section relocs w/ addend),
               Counter(folded branch ops), n_ins)} per FUNC symbol."""
    t = symtable(f)
    starts = sorted(t.values())
    def owner(a):
        cur = None
        for s in starts:
            if s <= a:
                cur = s
            else:
                break
        return cur
    byaddr = {}
    for n, a in t.items():
        byaddr.setdefault(a, n)   # first name wins, same rule as memberdiff
    r = subprocess.run([OBJDUMP, "-dr", f], capture_output=True, text=True)
    info = {n: [Counter(), Counter(), Counter(), 0] for n in byaddr.values()}
    for line in r.stdout.splitlines():
        m = re.match(r'^\s*([0-9a-f]+):\t[0-9a-f]{8} \t([a-z0-9.]+)', line)
        if m:
            fs = owner(int(m.group(1), 16))
            if fs is not None:
                rec = info[byaddr[fs]]
                rec[3] += 1
                op = fold(m.group(2))
                if op in BRANCHES:
                    rec[2][op] += 1
            continue
        m = re.match(r'^\s*([0-9a-f]+): (R_MIPS_\S+)\t(\S+)', line)
        if m:
            fs = owner(int(m.group(1), 16))
            if fs is None:
                continue
            rec = info[byaddr[fs]]
            sym = m.group(3)
            base = re.sub(r'\+0x[0-9a-f]+$', '', sym)
            if base.startswith('.'):
                rec[1][(m.group(2), sym)] += 1
            else:
                rec[0][(m.group(2), base)] += 1
    return info

def show(tag, ca, cb):
    for k in sorted(set(ca) | set(cb), key=str):
        a, b = ca.get(k, 0), cb.get(k, 0)
        if a != b:
            print(f"      {tag} {k}: ref x{a} / ours x{b}")

def main():
    ref, src = sys.argv[1], sys.argv[2]
    extra = sys.argv[3:]
    tmp = tempfile.mkdtemp()
    our = os.path.join(tmp, "our.o")
    r = subprocess.run([CC] + CFLAGS + extra + ["-c", src, "-o", our],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print("BUILD FAILED:")
        print(r.stderr[-3000:])
        return 1
    ia, ib = funcinfo(ref), funcinfo(our)
    strong = weak = clean = 0
    for n in sorted(set(ia) | set(ib)):
        if n not in ia or n not in ib:
            print(f"!! {n}: ONLY IN {'REF' if n in ia else 'OURS'}")
            strong += 1
            continue
        ra, rb = ia[n], ib[n]
        if ra[0] != rb[0]:
            print(f"!! {n}: NAMED-RELOC MISMATCH (STRONG -- a call or "
                  f"global differs; this is the sifcmd-bug class)")
            show("reloc", ra[0], rb[0])
            strong += 1
            continue
        msgs = []
        if ra[1] != rb[1]:
            msgs.append(("section-reloc (static/rodata references differ)",
                         ra[1], rb[1]))
        if ra[2] != rb[2]:
            msgs.append(("branch-shape (likely-folded op counts differ)",
                         ra[2], rb[2]))
        if msgs:
            print(f"-- {n}: WEAK diffs (ref {ra[3]} / ours {rb[3]} ins)")
            for tag, ca, cb in msgs:
                print(f"    {tag}:")
                show("", ca, cb)
            weak += 1
        else:
            clean += 1
    print(f"== {os.path.basename(ref)}: {clean} clean, {weak} weak, "
          f"{strong} STRONG of {clean+weak+strong}")
    return 1 if strong else 0

if __name__ == "__main__":
    sys.exit(main())
