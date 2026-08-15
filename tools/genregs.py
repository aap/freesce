#!/usr/bin/env python3
"""
genregs.py -- generate freesce's register headers from a description file.

    python3 tools/genregs.py regs/ee.regs regs/ee.preamble > include/eeregs.h

The point is that the register data lives in one machine-readable place
instead of being spread across a hand-maintained header, where the mask, the
shift, the bitfield struct and the accessor for a single field are four
things that have to agree.  Here they are one line, and everything else is
derived.  The description is also useful on its own -- for a memory viewer,
a tracer, or checking an emulator against it.

Description format
------------------

Blank lines are ignored, `#` starts a comment.  Indentation is significant
only in that field lines are indented under their register.

    block <text>
        Starts a section.  Emitted as a banner comment.

    note
    | <text>
    | <more text>
        A comment paragraph, one `|` line per output line so ASCII diagrams
        survive.  A note sticks to whatever follows it, so it stays with its
        register even though the generator reorders a block to put the
        address map first.

    reg <NAME> <width> [struct]
        Declares a register *type*: its field layout, independent of where it
        lives.  Width is 32, 64 or 128.  `struct` also emits a t<NAME>
        bitfield struct overlaying it.  Field lines follow, indented:

            <FIELD> <lsb>[:<width>] [nostruct] ["description"]

        `nostruct` keeps the field out of the bitfield struct while still
        emitting its macros -- for a register that exposes both a combined
        field and the individual bits inside it, like D_PCR.

        Fields need not be listed in order and gaps need no padding entries;
        the struct generator fills those in.

    alias <NAME> <OTHER> [struct]
        <NAME> has the same layout as <OTHER>.  Re-exports every field macro
        under the new name, so GS_DISPFB2_FBP_M works as well as
        GS_DISPFB_FBP_M, and typedefs t<NAME> if asked.

    raw
    > <text>
        Emitted verbatim.  For the handful of things the model does not
        cover -- IPU_CMD, whose read and write views overlap and so needs two
        different structs.

    at <NAME> <address> <width> <type|-> ["description"]
        A register at an address.  <type> names the `reg` or `alias` whose
        fields apply, or `-` for a register with no field breakdown.  Emits
        the pointer macro plus its DGET_/DPUT_ accessor pair.

Naming follows the SDK: REG_FIELD_M is a mask already shifted into place,
REG_FIELD_O is the shift, tREG is the bitfield struct.
"""

import sys


class Reg:
    def __init__(self, name, width, want_struct):
        self.name, self.width, self.want_struct = name, width, want_struct
        self.fields = []          # (name, lsb, width, description)
        self.nostruct = []        # same, but macros only -- see `nostruct`


def parse(path):
    """Read a description file into a list of (kind, payload) items."""
    items, regs, cur = [], {}, None
    for lineno, raw in enumerate(open(path), 1):
        if raw.startswith('>'):
            body = raw[1:].rstrip('\n')
            items.append(('rawline', body[1:] if body[:1] == ' ' else body))
            continue
        if raw.startswith('|'):
            body = raw[1:].rstrip('\n')
            items.append(('noteline', body[1:] if body[:1] == ' ' else body))
            continue
        line = raw.split('#')[0].rstrip()
        if not line.strip():
            continue
        indented = raw[0] in ' \t'
        word = line.split()

        if indented:
            if cur is None:
                sys.exit("%s:%d: field outside a reg" % (path, lineno))
            name, spec = word[0], word[1]
            lsb, _, w = spec.partition(':')
            desc = line.split('"')[1] if '"' in line else None
            f = (name, int(lsb), int(w) if w else 1, desc)
            (cur.nostruct if 'nostruct' in word[2:3] else cur.fields).append(f)
            continue

        cur = None
        kind = word[0]
        if kind == 'block':
            items.append(('block', line.split(None, 1)[1]))
        elif kind in ('note', 'raw'):
            pass                  # the '|' or '>' lines that follow are the body
        elif kind == 'reg':
            cur = Reg(word[1], int(word[2]), 'struct' in word[3:])
            regs[cur.name] = cur
            items.append(('reg', cur))
        elif kind == 'alias':
            items.append(('alias', (word[1], word[2], 'struct' in word[3:])))
        elif kind == 'at':
            desc = line.split('"')[1] if '"' in line else None
            items.append(('at', (word[1], word[2], int(word[3]),
                                 None if word[4] == '-' else word[4], desc)))
        else:
            sys.exit("%s:%d: unknown directive %r" % (path, lineno, kind))
    return items, regs


def banner(text):
    rule = '-' * 66
    return ('/* %s *\n *  %-66s*\n * %s */\n' % (rule, text, rule))


def mask(reg, lsb, w):
    """Format a field mask the way the SDK writes them, but safely.

    Anything reaching past bit 31 has to be built from a 64-bit constant, and
    a mask that merely touches bit 31 has to be unsigned or it sign-extends
    when it is widened.
    """
    val = (1 << w) - 1
    digits = 2 if val < 0x100 else (4 if val < 0x10000 else 8)
    lit = '0x%0*x' % (digits, val)
    if any(f[1] + f[2] > 32 for f in reg.fields + reg.nostruct):
        return '((uint64_t)%s << %2d)' % (lit, lsb)
    if lsb + w > 31:
        return '(%su << %2d)' % (lit, lsb)
    return '(%s << %2d)' % (lit, lsb)


def emit_struct(reg, out):
    """Bitfield struct overlaying the register.

    32-bit members wherever the layout allows it, which is what the SDK uses
    for the hardware registers -- a 64-bit register whose fields all sit
    inside one half becomes two words, and a half with nothing in it is a
    plain uint32_t rather than a run of padding bits.  Only a register with a
    field straddling bit 32 needs 64-bit bitfields.
    """
    fields = sorted(reg.fields, key=lambda f: f[1])
    straddles = any(f[1] < 32 < f[1] + f[2] for f in fields)
    unit = 64 if (straddles or reg.width == 64 and straddles) else 32
    words = 1 if reg.width <= 32 else reg.width // 32

    rows, pad, pos = [], 0, 0
    if unit == 64:
        for name, lsb, w, desc in fields:
            if lsb > pos:
                rows.append(('uint64_t', 'p%d' % pad, lsb - pos, None))
                pad += 1
            rows.append(('uint64_t', name, w, desc))
            pos = lsb + w
        if pos < reg.width:
            rows.append(('uint64_t', 'p%d' % pad, reg.width - pos, None))
    else:
        for word in range(words):
            base, top = word * 32, word * 32 + 32
            inword = [f for f in fields if base <= f[1] < top]
            if not inword and word:
                # nothing in this half: a plain word, not padding bits
                rows.append(('uint32_t', 'p%d' % pad, None, None))
                pad += 1
                continue
            pos = base
            for name, lsb, w, desc in inword:
                if lsb > pos:
                    rows.append(('uint32_t', 'p%d' % pad, lsb - pos, None))
                    pad += 1
                rows.append(('uint32_t', name, w, desc))
                pos = lsb + w
            if pos < top:
                rows.append(('uint32_t', 'p%d' % pad, top - pos, None))
                pad += 1

    nw = max(len(r[1]) for r in rows)
    out.append('typedef struct {\n')
    for ty, name, w, desc in rows:
        if w is None:
            out.append('\t%s %s;\n' % (ty, name))
        else:
            line = '\t%s %-*s : %2d;' % (ty, nw, name, w)
            out.append('%s%s\n' % (line, '\t/* %s */' % desc if desc else ''))
    out.append('} t%s;\n\n' % reg.name)


def generate(items, regs, preamble, guard):
    out = [open(preamble).read() if preamble else '']
    out.append('#ifndef %s\n#define %s\n\n#include <eetypes.h>\n' % (guard, guard))
    out.append('/* The SDK\'s eeregs.h includes this too, and code relies on it: librw\'s\n'
               ' * ps2device.cpp reaches DI/EI, FlushCache, AddIntcHandler and the INTC_*\n'
               ' * and DMAC_* channel numbers through <libdma.h> -> <eeregs.h> alone. It\n'
               ' * does not cycle; eekernel.h includes only eetypes.h, stdarg.h and stddef.h. */\n'
               '#include <eekernel.h>\n\n')
    out.append('#define _EE_REG32(a)\t((volatile uint32_t *)(a))\n'
               '#define _EE_REG64(a)\t((volatile uint64_t *)(a))\n'
               '#define _EE_REG128(a)\t((volatile uint128_t *)(a))\n')

    # group by block, and within a block put the address map first: it is the
    # part people look up, and the field definitions are long
    groups, cur = [], ('', [])
    for kind, item in items:
        if kind == 'block':
            groups.append(cur)
            cur = (item, [])
        else:
            cur[1].append((kind, item))
    groups.append(cur)
    groups = [g for g in groups if g[0] or g[1]]

    ordered = []
    for name, body in groups:
        if name:
            ordered.append(('block', name))
        # bundle each item with the note lines that precede it
        units, pending = [], []
        for kind, item in body:
            if kind in ('noteline', 'rawline'):
                if pending and pending[0][0] != kind:
                    units.append(('verbatim' if pending[0][0] == 'rawline'
                                  else None, pending, None))
                    pending = []
                pending.append((kind, item))
                continue
            units.append((kind, pending, item))
            pending = []
        if pending:
            units.append(('verbatim' if pending and pending[0][0] == 'rawline'
                          else None, pending, None))
        for want in (True, False):
            for kind, notes, item in units:
                if (kind == 'at') != want:
                    continue
                if notes:
                    lines = [t for _, t in notes]
                    ordered.append(('raw' if notes[0][0] == 'rawline'
                                    else 'note', lines))
                if kind and kind != 'verbatim':
                    ordered.append((kind, item))

    accessors, in_addrs = [], False
    for kind, item in ordered:
        if kind == 'block':
            out.append('\n' + banner(item))
            accessors.append((None, item))
        elif kind == 'raw':
            out.append('\n' + '\n'.join(item) + '\n')
            in_addrs = False
            continue
        elif kind == 'note':
            if len(item) == 1:
                out.append('\n/* %s */\n' % item[0])
            else:
                out.append('\n/*\n')
                out += [(' * %s\n' % l).rstrip() + '\n' for l in item]
                out.append(' */\n')
            in_addrs = False
            continue
        elif kind == 'reg':
            reg = item
            if not reg.fields and not reg.nostruct:
                continue
            out.append('\n')
            fields = sorted(reg.fields + reg.nostruct, key=lambda f: f[1])
            nw = max(len(f[0]) for f in fields) + len(reg.name) + 3
            for name, lsb, w, desc in fields:
                sym = '%s_%s_M' % (reg.name, name)
                out.append('#define %-*s\t%s%s\n'
                           % (nw, sym, mask(reg, lsb, w),
                              '\t/* %s */' % desc if desc else ''))
            out.append('\n')
            for name, lsb, w, desc in fields:
                out.append('#define %-*s\t(%2d)\n' % (nw, '%s_%s_O' % (reg.name, name), lsb))
            if reg.want_struct:
                out.append('\n')
                emit_struct(reg, out)
        elif kind == 'alias':
            name, other, want_struct = item
            src = regs[other]
            out.append('\n')
            allf = src.fields + src.nostruct
            nw = max(len(f[0]) for f in allf) + len(name) + 3
            for f in sorted(allf, key=lambda f: f[1]):
                out.append('#define %-*s\t%s_%s_M\n' % (nw, '%s_%s_M' % (name, f[0]), other, f[0]))
            for f in sorted(allf, key=lambda f: f[1]):
                out.append('#define %-*s\t%s_%s_O\n' % (nw, '%s_%s_O' % (name, f[0]), other, f[0]))
            if want_struct:
                out.append('\ntypedef t%s t%s;\n' % (other, name))
        elif kind == 'at':
            name, addr, width, _type, desc = item
            if not in_addrs:
                out.append('\n')
            out.append('#define %-14s _EE_REG%d(%s)%s\n'
                       % (name, width, addr, '\t/* %s */' % desc if desc else ''))
            accessors.append((name, None))
        in_addrs = (kind == 'at')

    out.append('\n' + banner('Accessors'))
    out.append('\n/*\n * One pair per register, the SDK spelling for a plain'
               ' read or write of\n * a whole register.\n */\n')
    for name, block in accessors:
        if name is None:
            out.append('\n/* %s */\n' % block)
            continue
        # the parens must touch the name -- a space here would quietly make
        # these object-like macros
        out.append('#define %-20s\t(*%s)\n' % ('DGET_%s()' % name, name))
        out.append('#define %-20s\t(*%s = (x))\n' % ('DPUT_%s(x)' % name, name))
    out.append('\n#endif /* %s */\n' % guard)
    return ''.join(out)


if __name__ == '__main__':
    desc = sys.argv[1]
    pre = sys.argv[2] if len(sys.argv) > 2 else None
    items, regs = parse(desc)
    sys.stdout.write(generate(items, regs, pre, '_EEREGS_H_'))
