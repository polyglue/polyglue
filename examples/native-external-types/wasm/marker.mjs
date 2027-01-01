// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
export class Marker {
    constructor(title, onTap) {
        this.title = title;
        this.onTap = onTap;
        Object.freeze(this);
    }

    tap() {
        return this.onTap();
    }
}
