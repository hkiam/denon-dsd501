# Ghidra headless post-script: dump PIC24 structure for the Denon DSD-501 MCU FW.
# Runs after auto-analysis. Writes text reports into the directory given as the
# first script arg. Jython 2.7 (Ghidra). Treat the firmware as untrusted data.
# @category DSD501

import os
from ghidra.program.model.symbol import RefType
from ghidra.program.model.listing import CodeUnit

args = getScriptArgs()
outdir = args[0] if len(args) > 0 else "/out"
if not os.path.isdir(outdir):
    os.makedirs(outdir)

fm = currentProgram.getFunctionManager()
listing = currentProgram.getListing()
st = currentProgram.getSymbolTable()
mem = currentProgram.getMemory()
refmgr = currentProgram.getReferenceManager()

def w(f, s):
    f.write(s + "\n")

# ---- 1. overview + entry ----
with open(os.path.join(outdir, "overview.txt"), "w") as f:
    w(f, "program: %s" % currentProgram.getName())
    w(f, "language: %s" % currentProgram.getLanguageID())
    w(f, "image base: %s" % currentProgram.getImageBase())
    w(f, "min/max addr: %s / %s" % (mem.getMinAddress(), mem.getMaxAddress()))
    w(f, "function count: %d" % fm.getFunctionCount())
    w(f, "")
    w(f, "=== entry point disassembly (reset vector target) ===")
    ep = None
    for e in st.getExternalEntryPointIterator():
        ep = e
        break
    # reset is at addr 0; follow its GOTO
    a = toAddr(0)
    cu = listing.getCodeUnitAt(a)
    for i in range(6):
        if cu is None:
            break
        w(f, "%s  %s" % (cu.getAddress(), cu.toString()))
        cu = listing.getCodeUnitAfter(cu.getAddress())

# ---- 2. functions (sorted by size) with call counts ----
funcs = []
fi = fm.getFunctions(True)
while fi.hasNext():
    fn = fi.next()
    body = fn.getBody()
    size = body.getNumAddresses()
    callers = len(getReferencesTo(fn.getEntryPoint()))
    funcs.append((fn.getEntryPoint(), fn.getName(), size, callers))
with open(os.path.join(outdir, "functions.txt"), "w") as f:
    w(f, "total functions: %d" % len(funcs))
    w(f, "addr\tname\tsize_bytes\tnum_refs")
    for a, n, s, c in sorted(funcs, key=lambda x: -x[2]):
        w(f, "%s\t%s\t%d\t%d" % (a, n, s, c))

# ---- 3. strings with addresses and xrefs ----
def is_printable(s):
    if len(s) < 4:
        return False
    ok = 0
    for ch in s:
        o = ord(ch)
        if 32 <= o < 127:
            ok += 1
    return ok >= len(s) * 0.9

with open(os.path.join(outdir, "strings.txt"), "w") as f:
    di = listing.getDefinedData(True)
    while di.hasNext():
        d = di.next()
        try:
            v = d.getValue()
        except:
            continue
        dt = d.getDataType().getName().lower()
        if "char" in dt or "string" in dt or "unicode" in dt:
            sval = d.getDefaultValueRepresentation()
            refs = getReferencesTo(d.getAddress())
            xr = ",".join([str(r.getFromAddress()) for r in refs][:8])
            w(f, "%s\t%s\tXREF[%d]:%s" % (d.getAddress(), sval, len(refs), xr))

# ---- 4. memory-mapped SFR accesses: collect references into data space ----
# PIC24 SFRs live in data memory 0x0000-0x07FF. Ghidra maps them; we dump
# instructions that reference known peripheral SFR names (SPI, DMA, etc.)
with open(os.path.join(outdir, "sfr_refs.txt"), "w") as f:
    w(f, "=== symbols whose name hints at peripherals ===")
    syms = st.getAllSymbols(True)
    hints = ("SPI", "U1", "U2", "I2C", "DMA", "OC", "IC", "T1", "T2", "T3",
             "T4", "T5", "PORT", "LAT", "TRIS", "INT", "IFS", "IEC", "IPC",
             "PMD", "RP", "OSC", "CLK", "PLL")
    seen = set()
    while syms.hasNext():
        s = syms.next()
        nm = s.getName()
        up = nm.upper()
        if any(h in up for h in hints) and nm not in seen:
            seen.add(nm)
            refs = getReferencesTo(s.getAddress())
            if len(refs) > 0:
                xr = ",".join([str(r.getFromAddress()) for r in refs][:12])
                w(f, "%s\t%s\trefs=%d\t%s" % (s.getAddress(), nm, len(refs), xr))

print("DumpPic24: wrote reports to %s" % outdir)
