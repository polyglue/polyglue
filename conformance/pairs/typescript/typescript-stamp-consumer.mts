import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import type { StampPartner } from "../generated/js/pairs.mjs";

import { TypeScriptEquality } from "./typescript-equality.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";
import { TypeScriptStampCases } from "./typescript-stamp-cases.mjs";

// Calls every operation of a stamp partner from TypeScript and records each passed case.
export class TypeScriptStampConsumer {
    static verify(partner: StampPartner, recorder: TypeScriptRecorder): void {
        recorder.run(TypeScriptStampCases.dates, (value) => partner.nextDate(value), (value) => partner.echoDate(value));
        recorder.run(TypeScriptStampCases.times, (value) => partner.nextTime(value), (value) => partner.echoTime(value));
        recorder.run(TypeScriptStampCases.timestamps, (value) => partner.nextTimestamp(value), (value) => partner.echoTimestamp(value));
        recorder.run(TypeScriptStampCases.durations, (value) => partner.nextDuration(value), (value) => partner.echoDuration(value));
        recorder.run(TypeScriptStampCases.uuids, (value) => partner.nextUuid(value), (value) => partner.echoUuid(value));
        recorder.run(TypeScriptStampCases.levels, (value) => partner.nextLevel(value), (value) => partner.echoLevel(value));
        recorder.run(TypeScriptStampCases.accesses, (value) => partner.nextAccess(value), (value) => partner.echoAccess(value));
        TypeScriptStampConsumer.verifyBadges(partner, recorder);
        TypeScriptStampConsumer.verifyRejections(partner, recorder);
    }

    // Enums and flags travel as record fields and inside list elements.
    private static verifyBadges(partner: StampPartner, recorder: TypeScriptRecorder): void {
        const { low, high } = TypeScriptStampCases;
        const fields = partner.nextBadge(low).equals(high);
        const elements = TypeScriptEquality.same(partner.reversedBadges([low, low, high]), [high, low, low]);
        recorder.require(fields && elements, "named-types.enum.members", "record-and-collection");
        recorder.require(fields && elements, "named-types.flags.combined", "record-and-collection");
    }

    // The generated code refuses a value that the type does not allow, and a provider that returns one fails its call.
    private static verifyRejections(partner: StampPartner, recorder: TypeScriptRecorder): void {
        const sentDate = TypeScriptRecorder.refuses(() => partner.echoDate(TypeScriptStampCases.distantDate));
        recorder.require(sentDate && TypeScriptRecorder.failure(() => partner.distantDate()) !== PolyGlueStatus.Ok, "time-uuid.date.out-of-range", "invalid-values");
        const sentLevel = TypeScriptRecorder.refuses(() => partner.echoLevel(TypeScriptStampCases.unknownLevel));
        recorder.require(sentLevel && TypeScriptRecorder.failure(() => partner.unknownLevel()) !== PolyGlueStatus.Ok, "named-types.enum.unknown-value", "invalid-values");
        const sentAccess = TypeScriptRecorder.refuses(() => partner.echoAccess(TypeScriptStampCases.unknownAccess));
        recorder.require(sentAccess && TypeScriptRecorder.failure(() => partner.unknownAccess()) !== PolyGlueStatus.Ok, "named-types.flags.unknown-bits", "invalid-values");
    }
}
