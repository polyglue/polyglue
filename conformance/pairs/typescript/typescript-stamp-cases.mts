import { Access, Badge, Level } from "../generated/js/pairs.mjs";

import type { Table } from "./typescript-cases.mjs";

const hour = 3_600_000;
const unknownNumber: number = 99;
const unknownBits: number = 4;

// The dates, times, identifiers, enums and flags of TypeScript.
export class TypeScriptStampCases {
    static readonly dates: Table<string> = [
        ["time-uuid.date.calendar", "2024-02-29"],
        ["time-uuid.date.timezone-independence", "9999-12-31"],
    ];
    static readonly times: Table<string> = [
        ["time-uuid.time.time-of-day", "09:30:00"],
        ["time-uuid.time.end-of-day", "23:59:59.999999"],
    ];
    static readonly timestamps: Table<Date> = [
        ["time-uuid.timestamp.utc-instant", new Date(1_000_000_000_000)],
        ["time-uuid.timestamp.precision", new Date(-1)],
    ];
    static readonly durations: Table<number> = [
        ["time-uuid.duration.precision", 48 * hour + 0.001],
        ["time-uuid.duration.negative", -1_500.001],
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
        ["", 0],
        ["", Access.Back],
        ["named-types.flags.combined", (Access.Front | Access.Roof) >>> 0],
    ];
    static readonly low = new Badge(Level.Low, Access.Front | Access.Roof);
    static readonly high = new Badge(Level.High, 0);
    static readonly badges: Table<Badge> = [
        ["", TypeScriptStampCases.low],
        ["", TypeScriptStampCases.high],
    ];
    // A cast reaches these values, although no declared constant has them.
    static readonly unknownLevel = unknownNumber as Level;
    static readonly unknownAccess = unknownBits as Access;
    // The type of a date is any string, and the generated code refuses this one.
    static readonly distantDate = "10000-01-01";
}
