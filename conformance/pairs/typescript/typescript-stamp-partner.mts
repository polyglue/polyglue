import { StampPartner } from "pairs";
import type { Access, Badge, Level, PolyGlueDate } from "pairs";

import { TypeScriptCases } from "./typescript-cases.mjs";
import { TypeScriptStampCases } from "./typescript-stamp-cases.mjs";

// The partner that TypeScript implements for dates, times, identifiers, enums and flags.
export class TypeScriptStampPartner extends StampPartner {
  nextDate(value: PolyGlueDate): PolyGlueDate {
    return TypeScriptCases.follow(TypeScriptStampCases.dates, value);
  }

  nextTimestamp(value: bigint): bigint {
    return TypeScriptCases.follow(TypeScriptStampCases.timestamps, value);
  }

  nextDuration(value: bigint): bigint {
    return TypeScriptCases.follow(TypeScriptStampCases.durations, value);
  }

  nextUuid(value: string): string {
    return TypeScriptCases.follow(TypeScriptStampCases.uuids, value);
  }

  nextLevel(value: Level): Level {
    return TypeScriptCases.follow(TypeScriptStampCases.levels, value);
  }

  nextAccess(value: Access): Access {
    return TypeScriptCases.follow(TypeScriptStampCases.accesses, value);
  }

  nextBadge(value: Badge): Badge {
    return TypeScriptCases.follow(TypeScriptStampCases.badges, value);
  }

  reversedBadges(value: ReadonlyArray<Badge>): ReadonlyArray<Badge> {
    return [...value].reverse();
  }

  echoDate(value: PolyGlueDate): PolyGlueDate {
    return value;
  }

  echoTimestamp(value: bigint): bigint {
    return value;
  }

  echoDuration(value: bigint): bigint {
    return value;
  }

  echoUuid(value: string): string {
    return value;
  }

  echoLevel(value: Level): Level {
    return value;
  }

  echoAccess(value: Access): Access {
    return value;
  }

  distantDate(): PolyGlueDate {
    return TypeScriptStampCases.distantDate();
  }

  unknownLevel(): Level {
    return TypeScriptStampCases.unknownLevel;
  }

  unknownAccess(): Access {
    return TypeScriptStampCases.unknownAccess;
  }
}
