// Export functions, strings with their references, and decompiled C as text for searching.
// Args: <existing-output-directory>
// The output is derived from the original program: keep it out of the repository.
// @category MP123

import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;

import java.io.File;
import java.io.PrintWriter;
import java.util.TreeSet;

public class ExportText extends GhidraScript {
    private String where(Address a) {
        Function f = getFunctionContaining(a);
        return a + (f == null ? "" : "(" + f.getName() + ")");
    }

    @Override
    protected void run() throws Exception {
        File dir = new File(getScriptArgs()[0]);
        int functions = 0, thunks = 0, failed = 0, strings = 0;

        DecompInterface di = new DecompInterface();
        di.openProgram(currentProgram);
        try (PrintWriter list = new PrintWriter(new File(dir, "functions.tsv"), "UTF-8");
             PrintWriter code = new PrintWriter(new File(dir, "decompiled.c"), "UTF-8")) {
            list.println("address\tname\tbytes\tthunk_of\tsource\tcallers");
            for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
                monitor.checkCancelled();
                Function target = f.getThunkedFunction(true);
                TreeSet<String> callers = new TreeSet<>();
                for (Function c : f.getCallingFunctions(monitor)) callers.add(c.getEntryPoint().toString());
                list.println(f.getEntryPoint() + "\t" + f.getName() + "\t" + f.getBody().getNumAddresses()
                    + "\t" + (target == null ? "" : target.getEntryPoint())
                    + "\t" + f.getSymbol().getSource() + "\t" + String.join(",", callers));
                functions++;
                if (target != null) { thunks++; continue; }
                DecompileResults r = di.decompileFunction(f, 60, monitor);
                code.println("// ==== " + f.getName() + " @ " + f.getEntryPoint());
                if (r.decompileCompleted()) code.println(r.getDecompiledFunction().getC());
                else { code.println("// decompile failed: " + r.getErrorMessage()); failed++; }
            }
        }
        di.dispose();

        try (PrintWriter out = new PrintWriter(new File(dir, "strings.tsv"), "UTF-8")) {
            out.println("address\ttext\treferences");
            for (Data d : currentProgram.getListing().getDefinedData(true)) {
                if (!d.hasStringValue()) continue;
                TreeSet<String> refs = new TreeSet<>();
                for (Reference r : getReferencesTo(d.getAddress())) refs.add(where(r.getFromAddress()));
                String text = String.valueOf(d.getValue()).replace("\\", "\\\\").replace("\t", "\\t")
                    .replace("\r", "\\r").replace("\n", "\\n");
                out.println(d.getAddress() + "\t" + text + "\t" + String.join(",", refs));
                strings++;
            }
        }
        println("exported " + functions + " functions (" + thunks + " thunks, " + failed
            + " failed to decompile) and " + strings + " strings");
    }
}
