import { type LocationService, Stop, type Tracker } from "./bundle/geo.mjs";
import { GeoPoint } from "./bundle/geo-point.mjs";

// The declarations take and return the app's GeoPoint in operations, records, optional values and implementations.
export const tracker: Tracker = { report: (point: GeoPoint): GeoPoint => point };

export async function verifyTypes(service: LocationService): Promise<void> {
  const moved: GeoPoint = service.move(service.current(), 1);
  const last: GeoPoint = await service.last();
  const nearest: GeoPoint | null = service.nearest([moved, last]);
  const held: GeoPoint = new Stop("Office", nearest ?? moved).point;
  service.follow(tracker, held);
  // @ts-expect-error A plain number is not a GeoPoint.
  service.move(1, 1);
}
