package polyglue.example;

import polyglue.example.ledger.TareScale;
import polyglue.example.pantry.Item;

// A Java tare scale of the ledger module. It inherits the pantry scale, so it keeps its tare when it crosses as a scale.
final class JavaTareScale implements TareScale {
    @Override
    public int weigh(Item item) {
        return item.grams() - 3;
    }

    @Override
    public int tare() {
        return 3;
    }
}
