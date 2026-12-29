// Ghidra headless post-script: dump PIC24 structure for the Denon DSD-501 MCU FW.
// Runs after auto-analysis. Writes text reports into the dir given as script arg 0.
// Treat the firmware as untrusted data.
// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashSet;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.FunctionIterator;
import ghidra.program.model.listing.FunctionManager;
import ghidra.program.model.listing.Listing;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import ghidra.program.model.symbol.SymbolIterator;
import ghidra.program.model.symbol.SymbolTable;

public class DumpPic24 extends GhidraScript {
    public void run() throws Exception {
        String[] args = getScriptArgs();
        String outdir = args.length > 0 ? args[0] : "/out";
        new File(outdir).mkdirs();

        // Raw Intel-HEX import sets no entry point, so nothing disassembled.
        // Seed disassembly (DisassembleCommand follows flow), read the reset
        // GOTO target, mark entry points, then re-run analysis to propagate.
        ghidra.app.cmd.disassemble.DisassembleCommand dc =
            new ghidra.app.cmd.disassemble.DisassembleCommand(toAddr(0), null, true);
        dc.applyTo(currentProgram, monitor);
        createFunction(toAddr(0), "reset");
        addEntryPoint(toAddr(0));
        // reset is "goto <main>"; follow its flow reference target
        ghidra.program.model.symbol.Reference[] rrefs =
            getReferencesFrom(toAddr(0));
        for (ghidra.program.model.symbol.Reference r : rrefs) {
            if (r.getReferenceType().isFlow()) {
                Address t = r.getToAddress();
                new ghidra.app.cmd.disassemble.DisassembleCommand(t, null, true)
                    .applyTo(currentProgram, monitor);
                createFunction(t, "main_entry");
                addEntryPoint(t);
            }
        }
        // IVT slots every 2 PA from 4..0x100: each is a GOTO to a handler.
        for (int pa = 4; pa <= 0x100; pa += 2) {
            try {
                new ghidra.app.cmd.disassemble.DisassembleCommand(toAddr(pa), null, true)
                    .applyTo(currentProgram, monitor);
            } catch (Exception e) {}
        }
        analyzeAll(currentProgram);

        FunctionManager fm = currentProgram.getFunctionManager();
        Listing listing = currentProgram.getListing();
        SymbolTable st = currentProgram.getSymbolTable();
        Memory mem = currentProgram.getMemory();

        // 1. overview + entry disasm
        PrintWriter f = new PrintWriter(new File(outdir, "overview.txt"));
        f.println("program: " + currentProgram.getName());
        f.println("language: " + currentProgram.getLanguageID());
        f.println("image base: " + currentProgram.getImageBase());
        f.println("min/max addr: " + mem.getMinAddress() + " / " + mem.getMaxAddress());
        f.println("function count: " + fm.getFunctionCount());
        f.println("");
        f.println("=== disassembly from addr 0 (reset) ===");
        Address a = toAddr(0);
        CodeUnit cu = listing.getCodeUnitAt(a);
        for (int i = 0; i < 8 && cu != null; i++) {
            f.println(cu.getAddress() + "  " + cu.toString());
            cu = listing.getCodeUnitAfter(cu.getAddress());
        }
        f.close();

        // 2. functions sorted by size
        ArrayList<Object[]> funcs = new ArrayList<Object[]>();
        FunctionIterator fi = fm.getFunctions(true);
        while (fi.hasNext()) {
            Function fn = fi.next();
            long size = fn.getBody().getNumAddresses();
            int callers = getReferencesTo(fn.getEntryPoint()).length;
            funcs.add(new Object[]{fn.getEntryPoint(), fn.getName(), size, callers});
        }
        Collections.sort(funcs, new Comparator<Object[]>() {
            public int compare(Object[] x, Object[] y) {
                return Long.compare((Long) y[2], (Long) x[2]);
            }
        });
        f = new PrintWriter(new File(outdir, "functions.txt"));
        f.println("total functions: " + funcs.size());
        f.println("addr\tname\tsize\trefs");
        for (Object[] o : funcs)
            f.println(o[0] + "\t" + o[1] + "\t" + o[2] + "\t" + o[3]);
        f.close();

        // 3. strings with xrefs
        f = new PrintWriter(new File(outdir, "strings.txt"));
        DataIterator di = listing.getDefinedData(true);
        while (di.hasNext()) {
            Data d = di.next();
            String dt = d.getDataType().getName().toLowerCase();
            if (dt.contains("char") || dt.contains("string") || dt.contains("unicode")) {
                String sval = d.getDefaultValueRepresentation();
                Reference[] refs = getReferencesTo(d.getAddress());
                StringBuilder xr = new StringBuilder();
                for (int i = 0; i < refs.length && i < 8; i++) {
                    if (i > 0) xr.append(",");
                    xr.append(refs[i].getFromAddress());
                }
                f.println(d.getAddress() + "\t" + sval + "\tXREF[" + refs.length + "]:" + xr);
            }
        }
        f.close();

        // 4. peripheral SFR symbol refs
        f = new PrintWriter(new File(outdir, "sfr_refs.txt"));
        String[] hints = {"SPI", "U1", "U2", "I2C", "DMA", "OC", "IC", "T1", "T2",
                "T3", "T4", "T5", "PORT", "LAT", "TRIS", "IFS", "IEC", "IPC",
                "PMD", "RPINR", "RPOR", "OSC", "CLK", "PLL", "AD1", "CVR", "CM"};
        SymbolIterator syms = st.getAllSymbols(true);
        HashSet<String> seen = new HashSet<String>();
        while (syms.hasNext()) {
            Symbol s = syms.next();
            String nm = s.getName();
            String up = nm.toUpperCase();
            boolean hit = false;
            for (String h : hints) if (up.contains(h)) { hit = true; break; }
            if (hit && !seen.contains(nm)) {
                seen.add(nm);
                Reference[] refs = getReferencesTo(s.getAddress());
                if (refs.length > 0) {
                    StringBuilder xr = new StringBuilder();
                    for (int i = 0; i < refs.length && i < 16; i++) {
                        if (i > 0) xr.append(",");
                        xr.append(refs[i].getFromAddress());
                    }
                    f.println(s.getAddress() + "\t" + nm + "\trefs=" + refs.length + "\t" + xr);
                }
            }
        }
        f.close();

        println("DumpPic24: wrote reports to " + outdir);
    }
}
