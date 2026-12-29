// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.listing.Instruction;

public class Diag5 extends GhidraScript {
    AddressSpace rom;
    Address ra(int off) { return rom.getAddress(off); }  // raw rom address, no scaling
    void dump(PrintWriter f, Address start, int count, String label) {
        f.println("=== " + label + " @ " + start + " ===");
        new DisassembleCommand(start, null, true).applyTo(currentProgram, monitor);
        Address a = start;
        for (int i = 0; i < count; i++) {
            Instruction ins = getInstructionAt(a);
            if (ins == null) { f.println(a + "  <no instr>"); break; }
            f.println(a + "  " + ins);
            Instruction nx = ins.getNext();
            if (nx == null) break;
            a = nx.getAddress();
        }
        f.println("");
    }
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        rom = currentProgram.getAddressFactory().getAddressSpace("rom");
        PrintWriter f = new PrintWriter(new File(outdir, "diag5.txt"));
        f.println("toAddr(0x5100) = " + toAddr(0x5100));
        f.println("rom.getAddress(0x5100) = " + ra(0x5100));
        f.println("rom.getAddress(0x2880) = " + ra(0x2880));
        f.println("");
        dump(f, ra(0x51c2), 24, "call-target rom:51c2 (raw)");
        dump(f, toAddr(0x51c2), 24, "toAddr(0x51c2)");
        f.close();
        println("Diag5 done");
    }
}
