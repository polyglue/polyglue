import { type LocationService, type MarkerBoard, type MarkerPicker, type RouteGuide, SpanGeoPoint, Stop, type Tracker } from "../generated/js/geo.mjs";
import { Distance } from "./distance.mjs";
import { GeoPoint } from "./geo-point.mjs";
import { Marker } from "./marker.mjs";

// The declarations take and return the app's GeoPoint and Distance in operations, records, optional values and implementations.
export const tracker: Tracker = { report: (point: GeoPoint): GeoPoint => point };

export async function verifyTypes(service: LocationService): Promise<void> {
    const moved: GeoPoint = service.move(service.current(), 1);
    const last: GeoPoint = await service.last();
    const nearest: GeoPoint | null = service.nearest([moved, last]);
    const held: GeoPoint = new Stop("Office", nearest ?? moved).point;
    service.follow(tracker, held);
    const leg = service.leg(service.walked(), null);
    const detour: Distance | null = leg.detour;
    const left: Distance = service.remaining(leg, detour ?? leg.length);
    service.measure({ add: (walked: Distance): Distance => walked }, left);
    // @ts-expect-error A plain number is not a Distance.
    service.remaining(leg, 1);
    // @ts-expect-error A plain number is not a GeoPoint.
    service.move(1, 1);
}

// Lists, generic records, callbacks and streams hold the app's types too.
export async function verifyRoutes(guide: RouteGuide, home: GeoPoint, total: Distance): Promise<GeoPoint[]> {
    const ends: SpanGeoPoint = guide.reversed(guide.ends([home, home]));
    const legs: readonly Distance[] = guide.legs(total, 1);
    guide.total(legs);
    const points: GeoPoint[] = [guide.walk(ends.start, (point: GeoPoint, walked: Distance): GeoPoint => (walked.meters > 0 ? point : ends.end))];

    for await (const point of guide.trail(home, 2)) {
        points.push(point);
    }

    // @ts-expect-error A list of numbers is not a list of distances.
    guide.total([1, 2]);
    return points;
}

// A resource is the app's Marker everywhere, and the interface behind it stays out of the signatures.
export async function verifyMarkers(board: MarkerBoard, home: GeoPoint): Promise<Marker[]> {
    const picker: MarkerPicker = { pick: (markers: readonly Marker[]): Marker => markers[0] ?? new Marker("Flag", () => 1), create: async (title: string): Promise<Marker> => new Marker(title, () => 1) };
    const found: Marker | null = board.find("Flag");
    const markers: Marker[] = [board.place(found ?? board.landmark("Tower")), board.pickWith(picker), board.unpin(board.pin(board.landmark("Bridge"), home)), await board.last()];

    for await (const marker of board.tour()) {
        markers.push(marker);
    }

    // @ts-expect-error A title is not a Marker.
    board.place("Flag");
    return markers;
}
