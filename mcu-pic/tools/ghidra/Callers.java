// For a set of target functions, dump each call site with the preceding N
// instructions (to capture register-number / value immediates set up in regs).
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

public class Callers extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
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
        // create functions from all CALL flow targets + analyze (proven in MapAll)
        HashSet<Address> cts = new HashSet<Address>();
        InstructionIterator it0 = currentProgram.getListing().getInstructions(true);
        while (it0.hasNext()) {
            Instruction ins = it0.next();
            if (ins.getFlowType().isCall()) for (Address t : ins.getFlows()) cts.add(t);
        }
        for (Address t : cts) if (getFunctionAt(t) == null) new CreateFunctionCmd(t).applyTo(currentProgram, monitor);
        analyzeChanges(currentProgram);

        long[] targets = {0x0110c2L, 0x011392L, 0x020b7eL, 0x020abcL, 0x023182L, 0x011eceL};
        PrintWriter f = new PrintWriter(new File(outdir, "caller_context.txt"));
        for (long tl : targets) {
            Address t = rom.getAddress(tl * 2);   // getAddress halves -> offset tl
            if (getFunctionAt(t) == null) t = rom.getAddress(tl); // fallback
            f.println("################ target rom:" + Long.toHexString(tl) + " ################");
            Reference[] refs = getReferencesTo(t);
            f.println("# ref count: " + refs.length);
            int shown = 0;
            for (Reference r : refs) {
                Instruction ins = getInstructionAt(r.getFromAddress());
                if (ins == null) continue;
                ArrayList<Instruction> ctx = new ArrayList<Instruction>();
                Instruction cur = ins;
                for (int i = 0; i < 9 && cur != null; i++) { ctx.add(0, cur); cur = cur.getPrevious(); }
                f.println("-- call from rom:" + r.getFromAddress() + " --");
                for (Instruction c : ctx) f.println("   " + c.getAddress() + "  " + c);
                if (++shown >= 20) break;
            }
            f.println();
        }
        f.close();
        println("Callers done");
    }
}
