import { JavaScriptCases } from "./javascript-cases.mjs";
import { JavaScriptStampCases } from "./javascript-stamp-cases.mjs";

// The partner that JavaScript implements for dates, times, identifiers, enums and flags.
export class JavaScriptStampPartner {
    nextDate(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.dates, value);
    }

    nextTime(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.times, value);
    }

    nextTimestamp(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.timestamps, value);
    }

    nextDuration(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.durations, value);
    }

    nextUuid(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.uuids, value);
    }

    nextLevel(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.levels, value);
    }

    nextAccess(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.accesses, value);
    }

    nextBadge(value) {
        return JavaScriptCases.follow(JavaScriptStampCases.badges, value);
    }

    reversedBadges(value) {
        return value.toReversed();
    }

    echoDate(value) {
        return value;
    }

    echoTime(value) {
        return value;
    }

    echoTimestamp(value) {
        return value;
    }

    echoDuration(value) {
        return value;
    }

    echoUuid(value) {
        return value;
    }

    echoLevel(value) {
        return value;
    }

    echoAccess(value) {
        return value;
    }

    distantDate() {
        return JavaScriptStampCases.distantDate();
    }

    unknownLevel() {
        return JavaScriptStampCases.unknownLevel;
    }

    unknownAccess() {
        return JavaScriptStampCases.unknownAccess;
    }
}
