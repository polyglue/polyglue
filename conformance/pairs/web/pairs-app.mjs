import { PolyGlue } from "../generated/support/wasm/polyglue.mjs";
import { Roster } from "../generated/js/pairs.mjs";

import { PairsRun } from "./pairs-run.mjs";

// Loads the app binary, runs the pairs and returns the passed cases, which the binary prints one per line. A guest is a host that starts as a program of its own, and its launcher returns its actions.
export async function runPairs(binary, guests = {}) {
    const lines = [];
    await PolyGlue.load(binary, { print: (line) => lines.push(line) });
    await new PairsRun(guests).verify();
    Roster.save("/dev/stdout");
    return lines;
}
