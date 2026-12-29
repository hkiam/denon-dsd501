// @category DSD501
import java.io.File;
import java.io.PrintWriter;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;

public class Diag3 extends GhidraScript {
    public void run() throws Exception {
        String outdir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/out";
        PrintWriter f = new PrintWriter(new File(outdir, "diag3.txt"));
        int[] addrs = {0x0, 0x2, 0x4, 0x6, 0x5100, 0x5102, 0xA200, 0xA204, 0x28f46};
        for (int ad : addrs) {
            Address a = toAddr(ad);
            byte[] buf = new byte[8];
            try {
                currentProgram.getMemory().getBytes(a, buf);
                StringBuilder sb = new StringBuilder();
                for (byte b : buf) sb.append(String.format("%02x ", b & 0xff));
                f.println(String.format("rom:%06x  bytes: %s", ad, sb));
            } catch (Exception e) {
                f.println(String.format("rom:%06x  <err %s>", ad, e));
            }
        }
        f.close();
        println("Diag3 done");
    }
}
