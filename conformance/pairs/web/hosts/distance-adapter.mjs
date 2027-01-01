import { Distance } from "./distance.mjs";

function validated(meters) {
    if (meters < 0) {
        throw new RangeError("The distance is negative");
    }

    return meters;
}

// Converts between the distance of the web app and its meters, and rejects a negative distance in both directions.
export class DistanceAdapter {
    static toRepresentation(value) {
        return validated(value.meters);
    }

    static fromRepresentation(value) {
        return new Distance(validated(value));
    }
}
