import { Point, stampsRecordCount } from "../generated/js/stamps.mjs";

const point = new Point(3, -4);

if (stampsRecordCount !== 1 || point.x + point.y !== -1) {
    throw new Error("The custom JavaScript template output is wrong");
}

console.log("JavaScript custom template passed");
