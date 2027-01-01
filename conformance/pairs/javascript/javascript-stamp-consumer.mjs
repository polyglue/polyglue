import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";

import { JavaScriptEquality } from "./javascript-equality.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";
import { JavaScriptStampCases } from "./javascript-stamp-cases.mjs";

// Calls every operation of a stamp partner from JavaScript and records each passed case.
export class JavaScriptStampConsumer {
    static async verify(partner, recorder) {
        recorder.run(JavaScriptStampCases.dates, partner.nextDate, partner.echoDate, partner);
        recorder.run(JavaScriptStampCases.times, partner.nextTime, partner.echoTime, partner);
        recorder.run(JavaScriptStampCases.timestamps, partner.nextTimestamp, partner.echoTimestamp, partner);
        recorder.run(JavaScriptStampCases.durations, partner.nextDuration, partner.echoDuration, partner);
        recorder.run(JavaScriptStampCases.uuids, partner.nextUuid, partner.echoUuid, partner);
        recorder.run(JavaScriptStampCases.levels, partner.nextLevel, partner.echoLevel, partner);
        recorder.run(JavaScriptStampCases.accesses, partner.nextAccess, partner.echoAccess, partner);
        // Enums and flags travel as record fields and inside list elements.
        const [[, low], [, high]] = JavaScriptStampCases.badges;
        const travelled = partner.nextBadge(low).equals(high) && JavaScriptEquality.same(partner.reversedBadges([high, low, high, high]), [high, high, low, high]);
        recorder.require(travelled, "named-types.enum.members", "record-and-collection");
        recorder.require(travelled, "named-types.flags.combined", "record-and-collection");

        // The generated code refuses a value that the type does not allow, and a provider that returns one fails its call.
        const rejections = {
            "time-uuid.date.out-of-range": [() => partner.echoDate(JavaScriptStampCases.distantDate), () => partner.distantDate()],
            "named-types.enum.unknown-value": [() => partner.echoLevel(JavaScriptStampCases.unknownLevel), () => partner.unknownLevel()],
            "named-types.flags.unknown-bits": [() => partner.echoAccess(JavaScriptStampCases.unknownAccess), () => partner.unknownAccess()],
        };

        for (const [name, [send, receive]] of Object.entries(rejections)) {
            recorder.require(JavaScriptRecorder.refuses(send) && (await JavaScriptRecorder.failure(receive)) !== PolyGlueStatus.Ok, name, "invalid-values");
        }
    }
}
