// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.FlowType;

public class Diag2 extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        // seed
        new DisassembleCommand(toAddr(0), null, true).applyTo(currentProgram, monitor);
        Address main = null;
        for (Reference r : getReferencesFrom(toAddr(0)))
            if (r.getReferenceType().isFlow()) main = r.getToAddress();
        new DisassembleCommand(main, null, true).applyTo(currentProgram, monitor);

        PrintWriter f = new PrintWriter(new File(outdir, "diag2.txt"));
        f.println("main entry = " + main);
        f.println("=== instructions from main (up to 60) ===");
        Address a = main;
        for (int i = 0; i < 60; i++) {
            Instruction ins = getInstructionAt(a);
            if (ins == null) { f.println(a + "  <no instr>"); break; }
            StringBuilder flows = new StringBuilder();
            for (Address fa : ins.getFlows()) flows.append(" ->" + fa);
            f.println(a + "  " + ins + "   [" + ins.getFlowType() + "]" + flows);
            a = ins.getNext() != null ? ins.getNext().getAddress() : ins.getMaxAddress().next();
        }
        // count call refs across whole listing now
        int calls = 0, jumps = 0;
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            FlowType ft = ins.getFlowType();
            if (ft.isCall()) calls++;
            if (ft.isJump() && !ft.isConditional()) jumps++;
        }
        f.println("");
        f.println("total instructions disassembled: " + countInstr());
        f.println("call instructions: " + calls + "  uncond jumps: " + jumps);
        f.close();
        println("Diag2 done");
    }
    int countInstr() {
        int n = 0;
        InstructionIterator it = currentProgram.getListing().getInstructions(true);
        while (it.hasNext()) { it.next(); n++; }
        return n;
    }
}
