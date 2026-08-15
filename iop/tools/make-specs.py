#!/usr/bin/env python3
"""make-specs -- install freesce specs into a gcc 2.8.1 IOP build tree.

Takes the default specs gcc 2.8.1 installed and swaps the link-related
records for the freesce IOP module pipeline (own wording, same
observable behavior as the SDK toolchain).

Usage: make-specs <gcc-lib-dir> [outfile]
  <gcc-lib-dir> = .../lib/gcc-lib/mipsel-scei-elfl/2.8.1
"""
import sys
import re

# spec records.  Line-continuations inside a record are "\" at end of
# physical line; the generated linker command uses REAL newlines and
# tabs (gcc 2.8.1's do_spec has no \n/\t escapes: "\X" emits X).
NL = "\n"                       # real newline -> separate command
TB = "\t"                       # real tab
CONT = "\\" + "\n"              # \   -> record continuation (real newline)

IOP_STARTFILE = "*startfile:" + "\n" + "crt0%O%s" + "\n\n"
IOP_ENDFILE = "*endfile:" + "\n\n"
IOP_LIB = "*lib:" + "\n\n"
IOP_LINK = "*link:" + "\n\n"
IOP_LINK_COMMAND = (
    "*link_command:" + "\n" +
    "%{!fsyntax-only:" + CONT +
    "  %{!c:%{!M:%{!MM:%{!E:%{!S:" + CONT +
    TB + "ioplibld %{t:-v} %{zi:--ignore-undef} -s %g.ilb.stub.s" + CONT +
    TB + TB + "%{!A:%{!nostdlib:%S}}" + CONT +
    TB + TB + "%{static:} %{L*} %D %o" + CONT +
    TB + TB + "%{!nostdlib:%{!nodefaultlibs:%G}}" + CONT +
    TB + TB + "%{!A:%{!nostdlib:%E}}" + CONT +
    TB + TB + ": %{ilb=*:%*}" + CONT +
    TB + TB + "%{!noiopilb:iop.ilb%s}" + NL +
    TB + "as %g.ilb.stub.s -o %g.ilb.stub%O" + NL +
    TB + "ld %l %{Map=*:-Map %*} -dc -r -o %g.iop.rel%O" + CONT +
    TB + TB + "%{!A:%{!nostdlib:%S}}" + CONT +
    TB + TB + "%{static:} %{L*} %D %o %g.ilb.stub%O" + CONT +
    TB + TB + "%{!nostdlib:%{!nodefaultlibs:%G}}" + CONT +
    TB + TB + "%{!A:%{!nostdlib:%E}}" + NL +
    TB + "iopcdtorsgen -o %g.iop.rel%O %g.iop.rel%O" + NL +
    TB + "iopfixup %{irx1:--irx1} %{s:-s} %{e*}" + CONT +
    TB + TB + "%{o*:-o %*}%{!o*:-o %b.irx} %g.iop.rel%O}}}}}}" + "\n"
)

REPLACE = {
    "*startfile:": IOP_STARTFILE,
    "*endfile:": IOP_ENDFILE,
    "*lib:": IOP_LIB,
    "*link:": IOP_LINK,
    "*link_command:": IOP_LINK_COMMAND,
}

def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    gcclib = sys.argv[1]
    outfile = sys.argv[2] if len(sys.argv) > 2 else gcclib + "/specs"
    default = open(gcclib + "/specs.orig").read()

    # split into records: "*name:" headers and their bodies
    lines = default.split("\n")
    out, i, replaced = [], 0, set()
    while i < len(lines):
        line = lines[i]
        if line.startswith("*") and ":" in line:
            key = line.split(":", 1)[0] + ":"
            if key in REPLACE:
                body = REPLACE[key].split("\n", 1)[1].rstrip("\n")
                # gcc's specs reader: empty records need a blank line
                # (3 newlines total before the next header), records
                # with bodies only 2.
                sep = "\n\n" if body.strip() == "" else "\n"
                out.append(REPLACE[key].rstrip("\n") + sep)
                replaced.add(key)
                # skip the old record body
                i += 1
                while i < len(lines) and not (
                        lines[i].startswith("*") and ":" in lines[i]):
                    i += 1
                continue
        out.append(line)
        i += 1
    # records not present in the file (e.g. *link_command, which the
    # driver normally takes from its built-in defaults) must still be
    # emitted: file records take precedence over the built-ins.
    for key in ("*startfile:", "*endfile:", "*lib:", "*link:",
                "*link_command:"):
        if key not in replaced:
            body = REPLACE[key].split("\n", 1)[1].rstrip("\n")
            sep = "\n\n" if body.strip() == "" else "\n"
            out.append(REPLACE[key].rstrip("\n") + sep)

    text = "\n".join(out)
    # legal layout: "<body>\n\n*next" for records with bodies, and
    # "*name:\n\n\n*next" for empty ones.  Collapse any other 3+ newline
    # runs (e.g. a trailing blank line before an appended record).
    text = re.sub(r"(?<!:)\n\n\n+", "\n\n", text)
    with open(outfile, "w") as f:
        f.write(text)
    print("wrote " + outfile)

main()
