package polyglue.example;

import java.util.List;
import java.util.Map;
import java.util.concurrent.Flow;
import polyglue.example.ledger.ColdLarder;
import polyglue.example.pantry.Item;
import polyglue.support.PolyGlueResult;

// A Java larder of the ledger module. Every operation but the last one comes from the pantry module, with its containers and its stream.
final class JavaLarder implements ColdLarder {
    private final List<Item> storedItems;

    JavaLarder(List<Item> items) {
        storedItems = items;
    }

    @Override
    public List<Item> stock(Item first) {
        return first == null ? storedItems : List.of(first);
    }

    @Override
    public PolyGlueResult<List<Item>, String> named(Map<String, Item> items) {
        return items.isEmpty() ? new PolyGlueResult.Failure<>("empty") : new PolyGlueResult.Success<>(List.copyOf(items.values()));
    }

    @Override
    public Flow.Publisher<Item> deliveries() {
        return new CountingPublisher<>(storedItems.size(), index -> storedItems.get((int) index), null);
    }

    @Override
    public int degrees() {
        return 4;
    }
}
