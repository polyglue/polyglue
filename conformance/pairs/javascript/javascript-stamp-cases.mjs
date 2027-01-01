import { Access, Badge, Level } from "../generated/js/pairs.mjs";

// The dates, times, identifiers, enums and flags of JavaScript.
export class JavaScriptStampCases {
    static dates = Object.entries({ "time-uuid.date.calendar": "2024-02-29", "time-uuid.date.timezone-independence": "9999-12-31" });
    static times = Object.entries({ "time-uuid.time.time-of-day": "09:30:00", "time-uuid.time.end-of-day": "23:59:59.999999" });
    static timestamps = Object.entries({ "time-uuid.timestamp.utc-instant": new Date("2001-09-09T01:46:40Z"), "time-uuid.timestamp.precision": new Date(-1) });
    static durations = Object.entries({ "time-uuid.duration.precision": 2 * 86400 * 1000 + 0.001, "time-uuid.duration.negative": -1500.001 });
    static uuids = Object.entries({ "-first": "ffeeddcc-bbaa-4988-8766-554433221100", "time-uuid.uuid.canonical-bytes": "00112233-4455-4677-8899-aabbccddeeff" });
    static levels = Object.entries({ "-low": Level.Low, "-middle": Level.Middle, "named-types.enum.members": Level.High });
    static accesses = Object.entries({ "-none": 0, "-back": Access.Back, "named-types.flags.combined": (Access.Roof | Access.Front) >>> 0 });
    static badges = Object.entries({ "-low": new Badge(Level.Low, Access.Front | Access.Roof), "-high": new Badge(Level.High, 0) });
    // No declared constant has these numbers.
    static unknownLevel = 99;
    static unknownAccess = 4;
    // The day after the last one has a year of five digits.
    static distantDate = "10000-01-01";
}
