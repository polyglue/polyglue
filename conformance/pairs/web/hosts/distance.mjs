// The distance in meters that the web app already has.
export class Distance {
    constructor(meters) {
        this.meters = meters;
        Object.freeze(this);
    }

    equals(other) {
        return other instanceof Distance && other.meters === this.meters;
    }
}
