import { Marker } from "./marker.mjs";

function validated(title) {
    if (title === "") {
        throw new RangeError("The marker has no title");
    }

    return title;
}

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
export class MarkerAdapter {
    static toRepresentation(value) {
        if (!(value instanceof Marker)) {
            throw new TypeError("Expected a Marker");
        }

        validated(value.title);
        return { title: () => value.title, tap: () => value.tap() };
    }

    static fromRepresentation(value) {
        return new Marker(validated(value.title()), () => value.tap());
    }
}
