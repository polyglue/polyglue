export class GeoPoint {
    constructor(latitude: number, longitude: number);
    readonly latitude: number;
    readonly longitude: number;
    equals(other: unknown): boolean;
}
