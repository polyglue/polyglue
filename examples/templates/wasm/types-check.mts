import { Point, stampsRecordCount } from "../generated/js/stamps.mjs";

const point: Point = new Point(3, -4);
const count: number = stampsRecordCount;

export const total: number = count + point.x + point.y;
