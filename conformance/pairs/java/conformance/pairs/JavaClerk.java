package conformance.pairs;

/** The clerk that Java implements. */
final class JavaClerk implements Clerk {
    private final int number;

    JavaClerk(int number) {
        this.number = number;
    }

    @Override
    public String name() {
        return "java:" + number;
    }
}
