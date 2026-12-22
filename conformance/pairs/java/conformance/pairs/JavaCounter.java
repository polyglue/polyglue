package conformance.pairs;

/** A counter that Java implements. */
final class JavaCounter implements Counter {
    private final String label;
    private int total;

    JavaCounter(String label, int start) {
        this.label = label;
        total = start;
    }

    @Override
    public String label() {
        return label;
    }

    @Override
    public int add(int amount) {
        total += amount;
        return total;
    }

    int total() {
        return total;
    }
}
