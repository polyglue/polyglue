import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import type { Partner } from "../generated/js/pairs.mjs";

import { TypeScriptCases } from "./typescript-cases.mjs";
import { TypeScriptRecorder } from "./typescript-recorder.mjs";

// Calls every operation of a partner from TypeScript and records each passed case.
export class TypeScriptConsumer {
    static verify(partner: Partner, recorder: TypeScriptRecorder): void {
        recorder.run(TypeScriptCases.booleans, (value) => partner.nextBool(value), (value) => partner.echoBool(value));
        recorder.run(TypeScriptCases.int8, (value) => partner.nextInt8(value), (value) => partner.echoInt8(value));
        recorder.run(TypeScriptCases.int16, (value) => partner.nextInt16(value), (value) => partner.echoInt16(value));
        recorder.run(TypeScriptCases.int32, (value) => partner.nextInt32(value), (value) => partner.echoInt32(value));
        recorder.run(TypeScriptCases.int64, (value) => partner.nextInt64(value), (value) => partner.echoInt64(value));
        recorder.run(TypeScriptCases.uint8, (value) => partner.nextUint8(value), (value) => partner.echoUint8(value));
        recorder.run(TypeScriptCases.uint16, (value) => partner.nextUint16(value), (value) => partner.echoUint16(value));
        recorder.run(TypeScriptCases.uint32, (value) => partner.nextUint32(value), (value) => partner.echoUint32(value));
        recorder.run(TypeScriptCases.uint64, (value) => partner.nextUint64(value), (value) => partner.echoUint64(value));
        recorder.run(TypeScriptCases.float32, (value) => partner.nextFloat32(value), (value) => partner.echoFloat32(value));
        recorder.run(TypeScriptCases.float64, (value) => partner.nextFloat64(value), (value) => partner.echoFloat64(value));
        recorder.run(TypeScriptCases.texts, (value) => partner.nextText(value), (value) => partner.echoText(value));
        recorder.run(TypeScriptCases.bytes, (value) => partner.nextBytes(value), (value) => partner.echoBytes(value));
        // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
        const sent = TypeScriptRecorder.refuses(() => partner.echoText(TypeScriptCases.malformedText));
        const received = TypeScriptRecorder.failure(() => partner.malformedText());
        recorder.require(sent && received !== PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values");
    }
}
