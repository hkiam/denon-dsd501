// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Instruction;

public class Diag4 extends GhidraScript {
    void dump(PrintWriter f, int start, int count, String label) {
        f.println("=== " + label + " @ rom:" + Integer.toHexString(start) + " ===");
        new DisassembleCommand(toAddr(start), null, true).applyTo(currentProgram, monitor);
        Address a = toAddr(start);
        for (int i = 0; i < count; i++) {
            Instruction ins = getInstructionAt(a);
            if (ins == null) { f.println(a + "  <no instr>"); break; }
            StringBuilder fl = new StringBuilder();
            for (Address fa : ins.getFlows()) fl.append(" ->" + fa);
            f.println(a + "  " + ins + "   [" + ins.getFlowType() + "]" + fl);
            Instruction nx = ins.getNext();
            if (nx == null) break;
            a = nx.getAddress();
        }
        f.println("");
    }
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        PrintWriter f = new PrintWriter(new File(outdir, "diag4.txt"));
        dump(f, 0x5100, 50, "candidate main (rom:5100)");
        dump(f, 0xA200, 30, "candidate at rom:A200 (2x literal)");
        f.close();
        println("Diag4 done");
    }
}
