// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.mem.MemoryBlock;

public class Diag extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        PrintWriter f = new PrintWriter(new File(outdir, "diag.txt"));
        f.println("=== address spaces ===");
        for (AddressSpace sp : currentProgram.getAddressFactory().getAllAddressSpaces())
            f.println(sp.getName() + "  type=" + sp.getType() + " size=" + sp.getSize()
                + " ptrsize=" + sp.getPointerSize());
        f.println("default space: " + currentProgram.getAddressFactory().getDefaultAddressSpace());
        f.println("");
        f.println("=== memory blocks ===");
        for (MemoryBlock b : currentProgram.getMemory().getBlocks())
            f.println(b.getName() + "  " + b.getStart() + ".." + b.getEnd()
                + "  r=" + b.isRead() + " w=" + b.isWrite() + " x=" + b.isExecute()
                + " size=" + b.getSize());
        f.println("");
        // try disassembling at code space addr 0
        AddressSpace code = currentProgram.getAddressFactory().getAddressSpace("code");
        AddressSpace rom = currentProgram.getAddressFactory().getAddressSpace("rom");
        f.println("code space = " + code);
        f.println("rom space = " + rom);
        Address a0 = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(0);
        f.println("default addr0 = " + a0);
        DisassembleCommand cmd = new DisassembleCommand(a0, null, true);
        boolean ok = cmd.applyTo(currentProgram, monitor);
        f.println("disassemble default@0 ok=" + ok + " status=" + cmd.getStatusMsg());
        // show bytes at a0
        byte[] buf = new byte[8];
        currentProgram.getMemory().getBytes(a0, buf);
        StringBuilder sb = new StringBuilder();
        for (byte bb : buf) sb.append(String.format("%02x ", bb & 0xff));
        f.println("bytes@default0: " + sb);
        f.println("instr@0: " + currentProgram.getListing().getInstructionAt(a0));
        f.close();
        println("Diag done");
    }
}
