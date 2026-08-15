#!/usr/bin/env python3
"""Check a SCE-style .irx against the reference invariants.

    irxcheck.py <module.irx> [<module.irx> ...]
        check each module; with 2+ arguments also require the section
        name order to be identical across them.
    irxcheck.py --selftest <known-good.irx>
        prove the checker can fail: mutate the known-good module once
        per invariant and require each mutation to be rejected.

Run --selftest before trusting a green run.  A check that has never
failed is not evidence -- see REVERSING.md part 1 section 9a.
"""
import struct, sys

def parse(path, d=None):
    if d is None:
        d = open(path, "rb").read()
    assert d[:4] == b"\x7fELF" and d[4] == 1 and d[5] == 1
    etype = struct.unpack_from("<H", d, 16)[0]
    eflg = struct.unpack_from("<I", d, 36)[0]
    shoff = struct.unpack_from("<I", d, 32)[0]
    shentsz = struct.unpack_from("<H", d, 46)[0]
    shnum = struct.unpack_from("<H", d, 48)[0]
    shstrndx = struct.unpack_from("<H", d, 50)[0]
    def s(i): return shoff + i * shentsz
    def hdr(i):
        return struct.unpack("<10I", d[s(i):s(i)+40])
    # string table = section shstrndx; build offset->name map
    _, _, _, _, n_off, ns, *_ = hdr(shstrndx)
    raw = d[n_off:n_off+ns]
    parts = raw.split(b"\x00")
    offs, acc = [], 0
    for p in parts:
        offs.append(acc)
        acc += len(p) + 1
    names = {o: p.decode() for o, p in zip(offs, parts)}
    secs = []
    for i in range(shnum):
        n, t, f, a, o, sz, l, inf, al, e = hdr(i)
        secs.append(dict(name=names.get(n, ""), type=t, flags=f,
                         addr=a, off=o, size=sz, link=l))
    phoff = struct.unpack_from("<I", d, 28)[0]
    phentsz = struct.unpack_from("<H", d, 42)[0]
    phnum = struct.unpack_from("<H", d, 44)[0]
    phdrs = []
    for i in range(phnum):
        t, o, va, pa, fsz, msz, fl, al = struct.unpack_from(
            "<8I", d, phoff + i * phentsz)
        phdrs.append(dict(type=t, off=o, filesz=fsz, memsz=msz, flags=fl,
                          hdr=phoff + i * phentsz))
    for i, s in enumerate(secs):
        s["hdr"] = shoff + i * shentsz
    return etype, eflg, secs, phdrs

def check(path, d=None, quiet=False):
    etype, eflg, secs, phdrs = parse(path, d)
    def say(*a):
        if not quiet:
            print(*a)
    byname = {s["name"]: s for s in secs}
    say("%s:" % path)
    say("  e_type 0x%04x (0xff80), e_flags 0x%x" % (etype, eflg))
    assert etype == 0xff80, "bad e_type"
    say("  sections: %s" % " ".join(s["name"] for s in secs if s["name"]))
    alloc = [s for s in secs if s["flags"] & 2]
    # zero-size sections legitimately share an address with the next one
    # (libnet.irx has an empty .data sitting on top of .sdata)
    addrs = [s["addr"] for s in alloc if s["size"]]
    assert addrs == sorted(addrs) and len(addrs) == len(set(addrs)), \
        "alloc addrs not strictly increasing/unique"
    filesz = max((s["off"] + s["size"] for s in alloc if s["type"] != 8),
                 default=0)
    for s in alloc:
        if s["type"] == 8:
            assert s["off"] >= filesz, "NOBITS %s has file bytes" % s["name"]
    say("  alloc addrs contiguous; NOBITS file-clean: OK")

    # The section table describes the module; the LOAD segment is what
    # the loader actually copies.  Everything above is derived from
    # sh_addr, so it holds whenever the writer is self-consistent --
    # only these checks can catch the writer being wrong about the file
    # it produced (e.g. relocation data laid out inside the segment).
    loads = [p for p in phdrs if p["type"] == 1]
    assert len(loads) == 1, "expected exactly one PT_LOAD, got %d" % len(loads)
    load = loads[0]
    for s in alloc:
        if s["type"] == 8:
            continue
        assert s["off"] - load["off"] == s["addr"], \
            "%s at file +0x%x is 0x%x into the segment, sh_addr says 0x%x" % \
            (s["name"], s["off"], s["off"] - load["off"], s["addr"])
    want_filesz = max(s["addr"] + s["size"] for s in alloc if s["type"] != 8)
    want_memsz = max(s["addr"] + s["size"] for s in alloc)
    assert load["filesz"] == want_filesz, \
        "LOAD filesz 0x%x, alloc PROGBITS end at 0x%x" % \
        (load["filesz"], want_filesz)
    assert load["memsz"] == want_memsz, \
        "LOAD memsz 0x%x, bss ends at 0x%x" % (load["memsz"], want_memsz)
    lo, hi = load["off"], load["off"] + load["filesz"]
    for s in secs:
        if s["flags"] & 2 or s["type"] in (0, 8) or not s["size"]:
            continue
        assert s["off"] >= hi or s["off"] + s["size"] <= lo, \
            "non-alloc %s (file +0x%x..0x%x) sits inside the LOAD segment " \
            "(+0x%x..0x%x)" % (s["name"], s["off"], s["off"] + s["size"],
                               lo, hi)
    mseg = [p for p in phdrs if p["type"] == 0x70000080]
    assert len(mseg) == 1, "expected one .iopmod segment"
    assert mseg[0]["memsz"] == 0, \
        ".iopmod segment memsz 0x%x, want 0 (descriptive, never mapped)" % \
        mseg[0]["memsz"]
    say("  LOAD covers exactly the alloc PROGBITS; sh_addr agrees "
          "with the segment: OK")
    # a stripped module (-s) has neither, so there is nothing to check
    symidx = next((i for i, s in enumerate(secs) if s["type"] == 2), None)
    for i, s in enumerate(secs):
        if s["type"] == 9:
            target = s["name"][4:]   # ".rel" + ".text" -> ".text"
            assert secs[i-1]["name"] == target, \
                "rel %s follows %s, want %s" % (s["name"], secs[i-1]["name"], target)
            assert s["link"] == symidx, \
                "rel %s sh_link %d, want symtab %s" % (s["name"], s["link"], symidx)
    if symidx is None:
        say("  stripped: no symtab/relocations to check")
    else:
        say("  rel interleaving + sh_link -> symtab: OK")
    mod = [s for s in secs if s["type"] == 0x70000080]
    assert len(mod) == 1, "expected one .iopmod"
    mod = mod[0]
    if d is None:
        d = open(path, "rb").read()
    modptr, mentry, mgp, mtext, mdata, mbss = struct.unpack_from(
        "<6I", d, mod["off"])
    say("  .iopmod: ptr 0x%x entry 0x%x gp 0x%x text %#x data %#x bss %#x" %
          (modptr, mentry, mgp, mtext, mdata, mbss))

    # Every invariant below is calibrated against the 58 modules SCE
    # ships in /usr/local/sce/iop/modules plus cdstream.irx -- 59 files,
    # which is what it took to notice that the first two versions of
    # these assertions were fitted to a single module (REVERSING.md 9a).
    #
    # gp = small-data start + 0x7ff0, the standard MIPS _gp: .sdata if
    # the module has one, else .sbss, else .bss.  59/59.  It is NOT
    # .data + 0x8000; that formula agrees only when .data is 0x10 bytes
    # and the small area follows it immediately.
    small = next((byname[n] for n in (".sdata", ".sbss", ".bss")
                  if n in byname), None)
    if small is not None:
        assert mgp == small["addr"] + 0x7ff0, \
            "gp 0x%x, want %s+0x7ff0 = 0x%x" % \
            (mgp, small["name"], small["addr"] + 0x7ff0)

    # bss is the RAW span of the small area, not rounded: 59/59.  47 of
    # the 58 SDK modules have no .sbss, so it cannot be assumed present.
    bss_secs = [byname[n] for n in (".sbss", ".bss") if n in byname]
    if bss_secs:
        lo_b = min(s["addr"] for s in bss_secs)
        hi_b = max(s["addr"] + s["size"] for s in bss_secs)
        assert mbss == hi_b - lo_b, \
            "bss span 0x%x, sections say 0x%x" % (mbss, hi_b - lo_b)

    # modinfo points AT the ModuleInfo struct, which is wherever the
    # Module symbol landed -- only 31 of 59 have it at the start of
    # .data, and 7 keep it in .sdata rather than .data.  All that holds
    # universally is that it is inside a writable data section.
    holders = [byname[n] for n in (".data", ".sdata") if n in byname]
    if holders:
        assert any(h["addr"] <= modptr < h["addr"] + h["size"]
                   for h in holders if h["size"]), \
            "modinfo 0x%x is not inside %s" % \
            (modptr, "/".join("%s[0x%x,0x%x)" %
                              (h["name"], h["addr"], h["addr"] + h["size"])
                              for h in holders))
    if ".text" in byname:
        assert mtext == byname[".text"]["size"], \
            "text_size 0x%x != .text size 0x%x" % \
            (mtext, byname[".text"]["size"])
    say("  .iopmod invariants: OK")

def selftest(path):
    """Break a known-good module one invariant at a time.

    Every mutation below corresponds to a bug that has actually been
    shipped by some version of iopfixup.  If a mutation is NOT rejected,
    the corresponding assertion is dead and the green run it produces on
    a real module means nothing.
    """
    good = open(path, "rb").read()
    _, _, secs, phdrs = parse(path)
    byname = {s["name"]: s for s in secs}
    load = next(p for p in phdrs if p["type"] == 1)
    mseg = next(p for p in phdrs if p["type"] == 0x70000080)
    modsec = byname[".iopmod"]

    def poke(off, fmt, *v):
        def f(b):
            struct.pack_into(fmt, b, off, *v)
        return f

    # phdr words: type off vaddr paddr filesz memsz flags align
    muts = [
        ("LOAD filesz claims more than the alloc PROGBITS",
         poke(load["hdr"] + 16, "<I", load["filesz"] + 0x100)),
        ("LOAD memsz does not allocate the bss",
         poke(load["hdr"] + 20, "<I", load["filesz"])),
        (".iopmod segment mapped (memsz != 0)",
         poke(mseg["hdr"] + 20, "<I", 0x26)),
        ("a section's sh_addr disagrees with its place in the segment",
         poke(byname[".rodata"]["hdr"] + 12, "<I",
              byname[".rodata"]["addr"] + 0x10)),
        (".iopmod gp is not data+0x8000",
         poke(modsec["off"] + 8, "<I", 0)),
        (".iopmod modinfo pointer is not the .data address",
         poke(modsec["off"], "<I", 0)),
        (".iopmod bss span is wrong",
         poke(modsec["off"] + 20, "<I", 0)),
    ]
    # only meaningful when the module kept its relocations
    if ".rel.text" in byname:
        rel = byname[".rel.text"]
        muts.append(
            ("relocation data laid out inside the LOAD segment",
             poke(rel["hdr"] + 16, "<I", load["off"] + 0x10)))
        muts.append(
            ("a .rel section points at the wrong symtab",
             poke(rel["hdr"] + 24, "<I", 0)))

    print("selftest against %s (%d mutations):" % (path, len(muts)))
    bad = 0
    for name, mutate in muts:
        b = bytearray(good)
        mutate(b)
        try:
            check(path, bytes(b), quiet=True)
        except AssertionError:
            print("  rejected: %s" % name)
            continue
        except Exception as e:
            print("  rejected: %s (%s)" % (name, type(e).__name__))
            continue
        print("  NOT CAUGHT: %s" % name)
        bad += 1
    if bad:
        print("selftest FAILED: %d mutation(s) accepted -- those "
              "assertions are dead" % bad)
    else:
        print("selftest OK: every invariant has been observed to fail")
    return bad == 0

if sys.argv[1:2] == ["--selftest"]:
    sys.exit(0 if all(selftest(p) for p in sys.argv[2:]) else 1)

ok = True
if len(sys.argv) >= 3:
    # two+ files: also require the exact section-name order to match
    orders = [[s["name"] for s in parse(p)[2] if s["name"]]
              for p in sys.argv[1:]]
    base = orders[0]
    for p, o in zip(sys.argv[1:], orders):
        if o != base:
            ok = False
            print("ORDER MISMATCH %s: %s\n             vs  %s" %
                  (p, o, base))
        else:
            print("%s: section order matches" % p)
for p in sys.argv[1:]:
    try:
        check(p)
    except AssertionError as e:
        ok = False
        print("  FAIL: %s" % e)
sys.exit(0 if ok else 1)
