// Ghidra headless: linear-sweep disassembly of the PIC24 image, robust to the
// rom-space word-addressing scale quirk in flow-following. Dumps:
//   listing.txt   full disassembly (rom-offset, bytes, mnemonic)
//   imm.txt       every instruction with a #immediate (protocol-constant hunting)
//   strings.txt   defined strings with their rom offsets
// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSpace;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.mem.MemoryBlock;

public class FullDisasm extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        new File(outdir).mkdirs();
        AddressSpace rom = currentProgram.getAddressFactory().getAddressSpace("rom");
        Memory mem = currentProgram.getMemory();

        // Linear sweep: disassemble one instruction at every even rom word-offset.
        long min = mem.getMinAddress().getOffset();
        long max = mem.getMaxAddress().getOffset();
        monitor.setMessage("linear sweep");
        for (long off = min; off <= max; off += 2) {
            Address a = rom.getAddress(off);
            if (getInstructionAt(a) != null) continue;
            if (getDataAt(a) != null && getDataAt(a).isDefined()) continue;
            // skip all-zero (phantom-high / NOP padding) quickly? keep NOPs too.
            DisassembleCommand dc = new DisassembleCommand(a, new AddressSet(a, a), false);
            dc.applyTo(currentProgram, monitor);
        }

        // Full listing dump
        PrintWriter f = new PrintWriter(new File(outdir, "listing.txt"));
        PrintWriter im = new PrintWriter(new File(outdir, "imm.txt"));
        Instruction ins = getFirstInstruction();
        int count = 0;
        while (ins != null) {
            long off = ins.getAddress().getOffset();
            String txt = ins.toString();
            f.println(String.format("%06x\t%s", off, txt));
            // immediates: capture "#0x..." operands
            if (txt.contains("#0x")) im.println(String.format("%06x\t%s", off, txt));
            ins = ins.getNext();
            count++;
        }
        f.close();
        im.close();

        // Strings
        PrintWriter st = new PrintWriter(new File(outdir, "strings.txt"));
        DataIterator di = currentProgram.getListing().getDefinedData(true);
        while (di.hasNext()) {
            Data d = di.next();
            String dt = d.getDataType().getName().toLowerCase();
            if (dt.contains("char") || dt.contains("string") || dt.contains("unicode"))
                st.println(String.format("%06x\t%s", d.getAddress().getOffset(),
                    d.getDefaultValueRepresentation()));
        }
        st.close();

        PrintWriter ov = new PrintWriter(new File(outdir, "sweep_overview.txt"));
        ov.println("instructions after sweep: " + count);
        ov.println("rom min/max offset: " + Long.toHexString(min) + " / " + Long.toHexString(max));
        for (MemoryBlock b : mem.getBlocks())
            ov.println("block " + b.getName() + " " + b.getStart() + ".." + b.getEnd());
        ov.close();
        println("FullDisasm: " + count + " instructions");
    }
}
