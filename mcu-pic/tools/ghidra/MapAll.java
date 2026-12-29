// Comprehensive PIC24 map using Ghidra-internal addressing (consistent even
// though raw-hex offsets look rescaled). Linear-sweep, build functions from CALL
// flow targets, classify each function by peripheral SFR usage, dump callers of
// the SPI/I2C functions, and resolve string xrefs.
// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import java.util.*;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.scalar.Scalar;

public class MapAll extends GhidraScript {
    AddressSpace rom;
    Memory mem;

    // SFR data-memory addresses (data space addresses are NOT rescaled)
    // PIC24FJ256GA106: SPI1 0x0240..0x0248, SPI2 0x0260..0x0268,
    // I2C1 0x0200..0x0210, I2C2 0x0210.., U1 0x0220.., U2 0x0230..
    boolean refsAddr(Function fn, long lo, long hi) {
        AddressSetView body = fn.getBody();
        InstructionIterator it = currentProgram.getListing().getInstructions(body, true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            int n = ins.getNumOperands();
            for (int i = 0; i < n; i++) {
                for (Object o : ins.getOpObjects(i)) {
                    if (o instanceof Scalar) {
                        long v = ((Scalar) o).getUnsignedValue();
                        if (v >= lo && v <= hi) return true;
                    } else if (o instanceof Address) {
                        long v = ((Address) o).getOffset();
                        if (v >= lo && v <= hi) return true;
                    }
                }
            }
        }
        return false;
    }

    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        new File(outdir).mkdirs();
        rom = currentProgram.getAddressFactory().getAddressSpace("rom");
        mem = currentProgram.getMemory();
        Listing listing = currentProgram.getListing();

        long min = mem.getMinAddress().getOffset(), max = mem.getMaxAddress().getOffset();
        // 1. linear sweep disassembly (no flow)
        for (long off = min; off <= max; off += 2) {
            Address a = rom.getAddress(off);
            if (getInstructionAt(a) != null) continue;
            Data d = getDataAt(a);
            if (d != null && d.isDefined()) continue;
            new DisassembleCommand(a, new AddressSet(a, a), false).applyTo(currentProgram, monitor);
        }
        // 2. collect CALL + GOTO flow targets (Ghidra Address objects, consistent)
        HashSet<Address> targets = new HashSet<Address>();
        InstructionIterator it = listing.getInstructions(true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            FlowType ft = ins.getFlowType();
            if (ft.isCall()) {
                for (Address t : ins.getFlows()) targets.add(t);
            }
        }
        // 3. create functions at every call target
        for (Address t : targets) {
            if (getFunctionAt(t) != null) continue;
            new CreateFunctionCmd(t).applyTo(currentProgram, monitor);
        }
        analyzeChanges(currentProgram);

        FunctionManager fm = currentProgram.getFunctionManager();
        // 4. classify functions
        PrintWriter ff = new PrintWriter(new File(outdir, "functions_map.txt"));
        ff.println("entry\tsize\tcallers\tflags(SPI1/SPI2/I2C1/U1/U2/TMR)");
        ArrayList<Function> spi1fns = new ArrayList<Function>();
        ArrayList<Function> i2cfns = new ArrayList<Function>();
        FunctionIterator fi = fm.getFunctions(true);
        int total = 0;
        while (fi.hasNext()) {
            Function fn = fi.next();
            total++;
            boolean spi1 = refsAddr(fn, 0x0240, 0x0248);
            boolean spi2 = refsAddr(fn, 0x0260, 0x0268);
            boolean i2c1 = refsAddr(fn, 0x0200, 0x0210);
            boolean u1 = refsAddr(fn, 0x0220, 0x022e);
            boolean u2 = refsAddr(fn, 0x0230, 0x023e);
            boolean tmr = refsAddr(fn, 0x0100, 0x0120);
            int callers = getReferencesTo(fn.getEntryPoint()).length;
            if (spi1) spi1fns.add(fn);
            if (i2c1) i2cfns.add(fn);
            String flags = (spi1?"SPI1 ":"")+(spi2?"SPI2 ":"")+(i2c1?"I2C1 ":"")+(u1?"U1 ":"")+(u2?"U2 ":"")+(tmr?"TMR ":"");
            if (!flags.isEmpty())
                ff.println(fn.getEntryPoint()+"\t"+fn.getBody().getNumAddresses()+"\t"+callers+"\t"+flags);
        }
        ff.println("# total functions: " + total);
        ff.close();

        // 5. SPI1 functions: dump each, with callers and all immediates
        PrintWriter sp = new PrintWriter(new File(outdir, "spi1_detail.txt"));
        for (Function fn : spi1fns) {
            sp.println("==== SPI1 fn " + fn.getEntryPoint() + " size=" + fn.getBody().getNumAddresses() + " ====");
            Reference[] cr = getReferencesTo(fn.getEntryPoint());
            StringBuilder cs = new StringBuilder("callers:");
            for (Reference r : cr) cs.append(" " + r.getFromAddress());
            sp.println(cs.toString());
            InstructionIterator iit = currentProgram.getListing().getInstructions(fn.getBody(), true);
            while (iit.hasNext()) {
                Instruction ins = iit.next();
                sp.println("  " + ins.getAddress() + "  " + ins);
            }
            sp.println();
        }
        sp.close();

        // 6. I2C1 functions (audio clock/codec candidates): entry + size + callers
        PrintWriter ic = new PrintWriter(new File(outdir, "i2c1_detail.txt"));
        for (Function fn : i2cfns) {
            ic.println("==== I2C1 fn " + fn.getEntryPoint() + " size=" + fn.getBody().getNumAddresses() + " ====");
            Reference[] cr = getReferencesTo(fn.getEntryPoint());
            StringBuilder cs = new StringBuilder("callers:");
            for (Reference r : cr) cs.append(" " + r.getFromAddress());
            ic.println(cs.toString());
            InstructionIterator iit = currentProgram.getListing().getInstructions(fn.getBody(), true);
            while (iit.hasNext()) { Instruction ins = iit.next(); ic.println("  " + ins.getAddress() + "  " + ins); }
            ic.println();
        }
        ic.close();

        // 7. string xrefs (after analysis Ghidra auto-created data refs)
        PrintWriter st = new PrintWriter(new File(outdir, "string_xrefs.txt"));
        DataIterator di = listing.getDefinedData(true);
        while (di.hasNext()) {
            Data d = di.next();
            String dt = d.getDataType().getName().toLowerCase();
            if (dt.contains("char") || dt.contains("string") || dt.contains("unicode")) {
                Reference[] refs = getReferencesTo(d.getAddress());
                if (refs.length == 0) continue;
                StringBuilder xr = new StringBuilder();
                for (int i=0;i<refs.length && i<10;i++) xr.append(" "+refs[i].getFromAddress());
                st.println(d.getAddress()+"\t"+d.getDefaultValueRepresentation()+"\tREF:"+xr);
            }
        }
        st.close();

        PrintWriter ov = new PrintWriter(new File(outdir, "map_overview.txt"));
        ov.println("total functions: " + total);
        ov.println("call targets found: " + targets.size());
        ov.println("SPI1 functions: " + spi1fns.size());
        ov.println("I2C1 functions: " + i2cfns.size());
        ov.close();
        println("MapAll done: " + total + " functions, " + spi1fns.size() + " SPI1, " + i2cfns.size() + " I2C1");
    }
}
