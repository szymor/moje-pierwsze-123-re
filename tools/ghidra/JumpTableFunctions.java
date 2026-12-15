// Create functions behind the linker's jump table, which auto-analysis leaves out when only
// C++ method tables refer to them.
// Args: none. Run before ExportText.java.
// @category MP123

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.address.AddressSet;
import ghidra.program.model.listing.Function;

public class JumpTableFunctions extends GhidraScript {
    @Override
    protected void run() throws Exception {
        Address a = toAddr(0x401005L), end = toAddr(0x402400L);
        int made = 0, failed = 0;
        AddressSet changed = new AddressSet();
        while (a.compareTo(end) < 0) {
            monitor.checkCancelled();
            if ((getByte(a) & 0xff) != 0xe9) { a = a.add(1); continue; }
            Address target = a.add(5 + getInt(a.add(1)));
            // A target in the middle of a function would mean the table was misread.
            if (getFunctionAt(target) == null && getFunctionContaining(target) == null
                    && currentProgram.getMemory().getBlock(target).isExecute()) {
                disassemble(target);
                Function f = createFunction(target, null);
                if (f == null) { println("no function at " + target); failed++; }
                else { made++; changed.add(f.getBody()); }
            }
            if (getFunctionAt(a) == null) { disassemble(a); createFunction(a, null); }
            a = a.add(5);
        }
        analyzeChanges(currentProgram);
        println("created " + made + " functions, " + failed + " failed");
    }
}
