import { StampPartner } from "../generated/js/pairs.mjs";
import type { Access, Badge, Level } from "../generated/js/pairs.mjs";

import { TypeScriptCases } from "./typescript-cases.mjs";
import { TypeScriptStampCases } from "./typescript-stamp-cases.mjs";

// The partner that TypeScript implements for dates, times, identifiers, enums and flags.
export class TypeScriptStampPartner extends StampPartner {
    nextDate(value: string): string {
        return TypeScriptCases.follow(TypeScriptStampCases.dates, value);
    }

    nextTime(value: string): string {
        return TypeScriptCases.follow(TypeScriptStampCases.times, value);
    }

    nextTimestamp(value: Date): Date {
        return TypeScriptCases.follow(TypeScriptStampCases.timestamps, value);
    }

    nextDuration(value: number): number {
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

    echoDate(value: string): string {
        return value;
    }

    echoTime(value: string): string {
        return value;
    }

    echoTimestamp(value: Date): Date {
        return value;
    }

    echoDuration(value: number): number {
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

    distantDate(): string {
        return TypeScriptStampCases.distantDate;
    }

    unknownLevel(): Level {
        return TypeScriptStampCases.unknownLevel;
    }

    unknownAccess(): Access {
        return TypeScriptStampCases.unknownAccess;
    }
}
