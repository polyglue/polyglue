import { MarkValue } from "../../generated/js/pairs.mjs";

import { Mark } from "./mark.mjs";

function validated(weight) {
    if (weight < 0) {
        throw new RangeError("The weight is negative");
    }

    return weight;
}

// Converts between the mark of the web app and its representation, and rejects a negative weight in both directions.
export class MarkAdapter {
    static toRepresentation(value) {
        return new MarkValue(value.label, validated(value.weight));
    }

    static fromRepresentation(value) {
        return new Mark(value.label, validated(value.weight));
    }
}
