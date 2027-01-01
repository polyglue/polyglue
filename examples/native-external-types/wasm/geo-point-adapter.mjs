import { GeoPoint } from "./geo-point.mjs";
import { GeoPointValue } from "../generated/js/geo.mjs";

function requireOnMap({ latitude, longitude }) {
    if (!(Math.abs(latitude) <= 90 && Math.abs(longitude) <= 180)) {
        throw new RangeError("The point is outside the map");
    }
}

// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions.
export class GeoPointAdapter {
    static toRepresentation(value) {
        if (!(value instanceof GeoPoint)) {
            throw new TypeError("Expected a GeoPoint");
        }

        requireOnMap(value);
        return new GeoPointValue(value.latitude, value.longitude);
    }

    static fromRepresentation(value) {
        requireOnMap(value);
        return new GeoPoint(value.latitude, value.longitude);
    }
}
