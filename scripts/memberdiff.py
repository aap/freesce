#!/usr/bin/env python3
"""memberdiff.py <refobj> <oursrc> [cc-args...] -- build+diff one member.

Builds the source with the parity toolchain (default: the 1.0 builder
2.9-ee-990721 from EB-S8220), disassembles both objects, and reports a
per-function normalized diff (fndiff2 logic) plus a member score.
"""
import os, re, subprocess, sys, tempfile
from difflib import SequenceMatcher

CC = os.environ.get("KERNL_CC", "/u/aap/lib/ps2/EB-S8220/sce/ee/gcc/bin/ee-gcc")
OBJDUMP = "/usr/local/freesce/ee/gcc/bin/ee-objdump"
CFLAGS = ["-O2", "-G0", "-mno-abicalls"]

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

def secsizes(f):
    out = subprocess.run(["readelf", "-S", f], capture_output=True,
                         text=True).stdout
    sizes = {}
    for line in out.splitlines():
        m = re.match(r'\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+[0-9a-f]+\s+'
                     r'[0-9a-f]+\s+([0-9a-f]+)', line)
        if m and m.group(1) in ('.data', '.rodata', '.bss'):
            sizes[m.group(1)] = int(m.group(2), 16)
    return sizes

def bounds(f, a):
    t = symtable(f)
    addrs = sorted(t.values())
    nxt = [x for x in addrs if x > a]
    return a, (nxt[0] if nxt else a + 0x1000) - a

def disasm(f, a, sz):
    r = subprocess.run([OBJDUMP, "-d", "-r", f"--start-address=0x{a:x}",
                        f"--stop-address=0x{a+sz:x}", f],
                       capture_output=True, text=True)
    ins = []
    for line in r.stdout.splitlines():
        m = re.match(r'^\s*[0-9a-f]+:\t(?:[0-9a-f]{8} )?([a-z0-9.]+)\s*(.*)$',
                     line)
        if m and not line.startswith('Disassembly'):
            ins.append((m.group(1), m.group(2)))
    return ins

def norm(ins):
    out = []
    for op, args in ins:
        args = re.sub(r'\$[a-z0-9]+', '$r', args)
        # branch/jump targets are layout-relative: mask them so a
        # function whose body matches but sits at a different offset
        # doesn't light up every branch line (jals to externals keep
        # their reloc text and differ only when the callee does).
        if op in ('b', 'beq', 'bne', 'beql', 'bnel', 'beqz', 'bnez',
                  'beqzl', 'bnezl', 'bgez', 'bgtz', 'blez', 'bltz',
                  'bgezl', 'bgtzl', 'blezl', 'bltzl', 'bc1f', 'bc1t'):
            args = re.sub(r'<[^>]+>', '<X>', args)
            args = re.sub(r'0x[0-9a-f]+', 'X', args)
        else:
            args = re.sub(r'[0-9a-f]{3,}', 'I', args)
        out.append((op, args))
    return out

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

    data_ok = True
    sref, sour = secsizes(ref), secsizes(our)
    for sec in ('.data', '.rodata', '.bss'):
        a, b = sref.get(sec, 0), sour.get(sec, 0)
        if a == 0 and b == 0:
            continue
        if a == b:
            print(f"== {sec}: EXACT ({a}B)")
        else:
            data_ok = False
            print(f"== {sec}: ref {a}B / ours {b}B, MISMATCH "
                  f"({b - a:+d}B) -- check the last symbol's declared "
                  f"size (readelf -s), not just its offset")

    tA, tB = symtable(ref), symtable(our)
    names = sorted(set(tA) | set(tB), key=lambda s: (tA.get(s, tB.get(s, 0)), s))
    total = exact = 0
    for s in names:
        if s not in tA or s not in tB:
            print(f"== {s}: ONLY IN {'REF' if s in tA else 'OURS'}")
            continue
        ra = bounds(ref, tA[s]); rb = bounds(our, tB[s])
        ia = disasm(ref, *ra); ib = disasm(our, *rb)
        na, nb = norm(ia), norm(ib)
        total += 1
        if na == nb:
            exact += 1
            print(f"== {s}: EXACT ({len(ia)} ins)")
            continue
        sm = SequenceMatcher(None, na, nb)
        print(f"== {s}: ref {len(ia)} / ours {len(ib)} ins, "
              f"ratio {sm.ratio():.2f}")
        ops = sm.get_opcodes()
        shown = 0
        for tag, i1, i2, j1, j2 in ops:
            if tag == 'equal':
                continue
            for k in range(max(i2 - i1, j2 - j1)):
                a = ia[i1+k] if i1+k < i2 else ('-', '-')
                b = ib[j1+k] if j1+k < j2 else ('-', '-')
                print(f"    ref : {a[0]:8s} {a[1]}")
                print(f"    ours: {b[0]:8s} {b[1]}")
                shown += 1
                if shown >= 12:
                    print("    ...")
                    break
            if shown >= 12:
                break
    print(f"-- {exact}/{total} functions exact")
    if not data_ok:
        print("-- DATA SECTION MISMATCH (see above)")
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
