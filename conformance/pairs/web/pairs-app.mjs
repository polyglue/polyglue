import { PolyGlue, Roster } from "pairs";

import { PairsRun } from "./pairs-run.mjs";

// Loads the app binary, runs the pairs and returns the passed cases, which the binary prints one per line.
export async function runPairs(binary) {
  const lines = [];
  await PolyGlue.load(binary, { print: (line) => lines.push(line) });
  await PairsRun.verify();
  Roster.save("/dev/stdout");
  return lines;
}
