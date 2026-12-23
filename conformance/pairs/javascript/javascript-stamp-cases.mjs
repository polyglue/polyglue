import { Access, Badge, Level, PolyGlueDate, PolyGlueTimestamp } from "pairs";

// The dates, times, identifiers, enums and flags of JavaScript.
export class JavaScriptStampCases {
  static dates = Object.entries({ "time-uuid.date.calendar": PolyGlueDate.fromEpochDays(19782), "time-uuid.date.timezone-independence": PolyGlueDate.fromEpochDays(2932896) });
  static timestamps = Object.entries({ "time-uuid.timestamp.utc-instant": PolyGlueTimestamp.fromDate(new Date("2001-09-09T01:46:40Z")), "time-uuid.timestamp.precision": -1n });
  static durations = Object.entries({ "time-uuid.duration.precision": 2n * 86400n * 1000000000n + 1n, "time-uuid.duration.negative": -(1500n * 1000000n + 1n) });
  static uuids = Object.entries({ "-first": "ffeeddcc-bbaa-4988-8766-554433221100", "time-uuid.uuid.canonical-bytes": "00112233-4455-4677-8899-aabbccddeeff" });
  static levels = Object.entries({ "-low": Level.Low, "-middle": Level.Middle, "named-types.enum.members": Level.High });
  static accesses = Object.entries({ "-none": Access.fromBits(0), "-back": Access.Back, "named-types.flags.combined": Access.combine(Access.Roof, Access.Front) });
  static badges = Object.entries({ "-low": new Badge(Level.Low, Access.combine(Access.Front, Access.Roof)), "-high": new Badge(Level.High, Access.fromBits(0)) });
  // No declared constant has these numbers.
  static unknownLevel = 99;
  static unknownAccess = 4;

  // No date object holds the day after the last one, so building it throws.
  static distantDate() {
    return PolyGlueDate.fromEpochDays(2932897);
  }
}
