package conformance.pairs;

/** A counter with an owner that Java implements. */
final class JavaNamedCounter implements NamedCounter {
    private final String label;
    private final String owner;
    private int total;

    JavaNamedCounter(String label, String owner) {
        this.label = label;
        this.owner = owner;
    }

    @Override
    public String label() {
        return label;
    }

    @Override
    public String owner() {
        return owner;
    }

    @Override
    public int add(int amount) {
        total += amount;
        return total;
    }
}
