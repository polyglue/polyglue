// The mark that the web app already has.
export class Mark {
    constructor(label, weight) {
        this.label = label;
        this.weight = weight;
        Object.freeze(this);
    }

    equals(other) {
        return other instanceof Mark && other.label === this.label && other.weight === this.weight;
    }
}
