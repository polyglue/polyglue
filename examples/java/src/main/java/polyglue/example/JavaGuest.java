package polyglue.example;

import polyglue.example.ledger.Visitor;

// A Java visitor that a Java publisher streams to C++.
final class JavaGuest implements Visitor {
    private final String storedNickname;

    JavaGuest(String nickname) {
        storedNickname = nickname;
    }

    @Override
    public String nickname() {
        return storedNickname;
    }
}
