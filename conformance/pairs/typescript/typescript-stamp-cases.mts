import { Access, Badge, Level, PolyGlueDate } from "pairs";

import type { Table } from "./typescript-cases.mjs";

const hour = 3_600_000_000_000n;
const unknownNumber: number = 99;
const unknownBits: number = 4;

// The dates, times, identifiers, enums and flags of TypeScript.
export class TypeScriptStampCases {
  static readonly dates: Table<PolyGlueDate> = [
    ["time-uuid.date.calendar", new PolyGlueDate(2024, 2, 29)],
    ["time-uuid.date.timezone-independence", new PolyGlueDate(9999, 12, 31)],
  ];
  static readonly timestamps: Table<bigint> = [
    ["time-uuid.timestamp.utc-instant", 1_000_000_000_000_000n],
    ["time-uuid.timestamp.precision", -1n],
  ];
  static readonly durations: Table<bigint> = [
    ["time-uuid.duration.precision", 48n * hour + 1n],
    ["time-uuid.duration.negative", -1_500_000_001n],
  ];
  static readonly uuids: Table<string> = [
    ["", "ffeeddcc-bbaa-4988-8766-554433221100"],
    ["time-uuid.uuid.canonical-bytes", "00112233-4455-4677-8899-aabbccddeeff"],
  ];
  static readonly levels: Table<Level> = [
    ["", Level.Low],
    ["", Level.Middle],
    ["named-types.enum.members", Level.High],
  ];
  static readonly accesses: Table<Access> = [
    ["", Access.fromBits(0)],
    ["", Access.Back],
    ["named-types.flags.combined", Access.combine(Access.Front, Access.Roof)],
  ];
  static readonly low = new Badge(Level.Low, Access.combine(Access.Front, Access.Roof));
  static readonly high = new Badge(Level.High, Access.fromBits(0));
  static readonly badges: Table<Badge> = [
    ["", TypeScriptStampCases.low],
    ["", TypeScriptStampCases.high],
  ];
  // A cast reaches these values, although no declared constant has them.
  static readonly unknownLevel = unknownNumber as Level;
  static readonly unknownAccess = unknownBits as Access;

  // No date object holds this date, so building it throws.
  static distantDate(): PolyGlueDate {
    return new PolyGlueDate(10_000, 1, 1);
  }
}
