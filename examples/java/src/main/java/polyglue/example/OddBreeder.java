package polyglue.example;

import java.util.concurrent.Flow;

// A breeder that names its dogs through the publisher a check hands it.
final class OddBreeder extends JavaBreeder {
    private final Flow.Publisher<String> storedNames;

    OddBreeder(Flow.Publisher<String> names) {
        storedNames = names;
    }

    @Override
    public Flow.Publisher<String> names() {
        return storedNames;
    }
}
