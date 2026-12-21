package polyglue.example;

import polyglue.example.ledger.Ledger;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;

// Runs without the app binary on the library path. The first call fails with MissingBinary and names the file, and a later call fails the same way.
public final class MissingBinaryCheck {
    private MissingBinaryCheck() {}

    public static void main(String[] arguments) {
        PolyGlueRuntimeError first = failure();
        PolyGlueRuntimeError second = failure();
        String message = first.getDetails().getMessage();

        if (first.getStatus() != PolyGlueStatus.MissingBinary || !message.contains(System.mapLibraryName("ledger_native"))) {
            throw new IllegalStateException("Unexpected failure: " + first.getStatus() + ": " + message);
        }

        if (second.getStatus() != PolyGlueStatus.MissingBinary) {
            throw new IllegalStateException("A later call reported " + second.getStatus());
        }

        System.out.println("Missing app binary reported: " + message);
    }

    private static PolyGlueRuntimeError failure() {
        try {
            Ledger.create("bank");
        } catch (PolyGlueRuntimeError error) {
            return error;
        }

        throw new IllegalStateException("Ledger.create ran without the app binary");
    }
}
