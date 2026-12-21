package polyglue.support;

/** One take from a native stream: the call status, then for an event its kind, its terminal status and the decoded item. */
public final class StreamEvent<T> {
    public static final int ITEM = 1;
    public static final int END = 2;

    private final int storedStatus;
    private final int storedKind;
    private final int storedTerminal;
    private final T storedItem;

    public StreamEvent(int status, int kind, int terminal, T item) {
        storedStatus = status;
        storedKind = kind;
        storedTerminal = terminal;
        storedItem = item;
    }

    public int getStatus() {
        return storedStatus;
    }

    public int getKind() {
        return storedKind;
    }

    public int getTerminal() {
        return storedTerminal;
    }

    public T getItem() {
        return storedItem;
    }
}
