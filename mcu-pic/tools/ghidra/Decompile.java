// Decompile key register-engine functions to C. Sets up like MapAll (sweep +
// functions from call flows + analyze), then runs the decompiler on a target
// list and on the functions containing given probe addresses.
// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import java.util.*;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;

public class Decompile extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        new File(outdir).mkdirs();
        AddressSpace rom = currentProgram.getAddressFactory().getAddressSpace("rom");
        Memory mem = currentProgram.getMemory();
        long min = mem.getMinAddress().getOffset(), max = mem.getMaxAddress().getOffset();
        for (long off = min; off <= max; off += 2) {
            Address a = rom.getAddress(off);
            if (getInstructionAt(a) != null) continue;
            Data d = getDataAt(a);
            if (d != null && d.isDefined()) continue;
            new DisassembleCommand(a, new AddressSet(a, a), false).applyTo(currentProgram, monitor);
        }
        HashSet<Address> cts = new HashSet<Address>();
        InstructionIterator it0 = currentProgram.getListing().getInstructions(true);
        while (it0.hasNext()) {
            Instruction ins = it0.next();
            if (ins.getFlowType().isCall()) for (Address t : ins.getFlows()) cts.add(t);
        }
        for (Address t : cts) if (getFunctionAt(t) == null) new CreateFunctionCmd(t).applyTo(currentProgram, monitor);
        analyzeChanges(currentProgram);

        // targets: I2C/audio handlers (Ghidra-offset values; getAddress halves -> *2)
        long[] targets = {0x01f3a6L, 0x01f5feL};
        // functions containing these file-offset probes (file_off = ghidra_off*2):
        // the two codec(0x51) I2C-write sites + their region.
        long[] probes = {0x03eedcL, 0x03ef20L, 0x03ed40L, 0x03ee90L};

        LinkedHashSet<Function> toDecomp = new LinkedHashSet<Function>();
        FunctionManager fm = currentProgram.getFunctionManager();
        for (long tl : targets) {
            Function fn = getFunctionAt(rom.getAddress(tl * 2));
            if (fn == null) fn = fm.getFunctionContaining(rom.getAddress(tl * 2));
            if (fn != null) toDecomp.add(fn);
        }
        for (long pl : probes) {
            Function fn = fm.getFunctionContaining(rom.getAddress(pl));
            if (fn != null) toDecomp.add(fn);
        }

        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        PrintWriter f = new PrintWriter(new File(outdir, "decompiled.c"));
        for (Function fn : toDecomp) {
            f.println("/* ================= " + fn.getName() + " @ " + fn.getEntryPoint()
                + " size=" + fn.getBody().getNumAddresses() + " ================= */");
            DecompileResults r = dec.decompileFunction(fn, 60, monitor);
            if (r != null && r.decompileCompleted()) {
                f.println(r.getDecompiledFunction().getC());
            } else {
                f.println("// decompile failed: " + (r != null ? r.getErrorMessage() : "null"));
            }
            f.println();
        }
        f.close();
        dec.dispose();
        println("Decompile done: " + toDecomp.size() + " functions");
    }
}
