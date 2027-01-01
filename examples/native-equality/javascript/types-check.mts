// The declarations type the equality of records and variants, so strict TypeScript accepts these calls and rejects a variant compared with a record.
import { Point, Shape } from "../generated/js/shapes.mjs";

const same: boolean = new Point(1, 2).equals(new Point(1, 2));
const hash: number = new Point(1, 2).hashCode();
const variants: boolean = Shape.equals(Shape.Dot(), Shape.Circle(1));
const variantHash: number = Shape.hashCode(Shape.Polygon([new Point(1, 2)]));
// @ts-expect-error A record is not a Shape.
Shape.equals(new Point(1, 2), Shape.Dot());

export const checks = [same, hash, variants, variantHash];
