import { pathToFileURL } from "node:url";

const bindings = await import(pathToFileURL(process.argv[2]).href);
const point = new bindings.Point(3, -4);

if (bindings.stampsRecordCount !== 1 || point.x + point.y !== -1) {
    throw new Error("The custom JavaScript template output is wrong");
}

console.log("JavaScript custom template passed");
