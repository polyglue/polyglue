package polyglue.support;

/** One take from a native stream: the call status, then for an event its kind, its terminal status and the decoded item. */
public final class StreamEvent<T> {
    final int storedStatus;
    final int storedKind;
    final int storedTerminal;
    final T storedItem;

    public StreamEvent(int status, int kind, int terminal, T item) {
        storedStatus = status;
        storedKind = kind;
        storedTerminal = terminal;
        storedItem = item;
    }
}
