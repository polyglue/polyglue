package app.maps;

import java.util.function.IntSupplier;

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
public final class Marker {
    private final String title;
    private final IntSupplier onTap;

    public Marker(String title, IntSupplier onTap) {
        this.title = title;
        this.onTap = onTap;
    }

    public String title() {
        return title;
    }

    public int tap() {
        return onTap.getAsInt();
    }
}
