// The distance in meters the app already uses, which PolyGlue never generates.
export class Distance {
    constructor(meters) {
        this.meters = meters;
        Object.freeze(this);
    }

    equals(other) {
        return other instanceof Distance && other.meters === this.meters;
    }
}
