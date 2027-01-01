// Moves each point it receives east by the given degrees, so a large step leaves the map and its result fails to convert.
export class EastTracker {
    constructor(GeoPoint, degrees) {
        this.GeoPoint = GeoPoint;
        this.degrees = degrees;
    }

    report(point) {
        return new this.GeoPoint(point.latitude, point.longitude + this.degrees);
    }
}
