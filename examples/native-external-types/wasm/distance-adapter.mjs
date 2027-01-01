import { Distance } from "./distance.mjs";

function validated(meters) {
    if (!(meters >= 0 && Number.isFinite(meters))) {
        throw new RangeError("The distance is negative");
    }

    return meters;
}

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
export class DistanceAdapter {
    static toRepresentation(value) {
        if (!(value instanceof Distance)) {
            throw new TypeError("Expected a Distance");
        }

        return validated(value.meters);
    }

    static fromRepresentation(value) {
        return new Distance(validated(value));
    }
}
