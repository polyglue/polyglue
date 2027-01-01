// The map point the app already uses, which PolyGlue never generates.
export class GeoPoint {
    constructor(latitude, longitude) {
        this.latitude = latitude;
        this.longitude = longitude;
        Object.freeze(this);
    }

    equals(other) {
        return other instanceof GeoPoint && other.latitude === this.latitude && other.longitude === this.longitude;
    }
}
