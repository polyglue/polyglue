import { PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";

import { JavaScriptCases } from "./javascript-cases.mjs";
import { JavaScriptRecorder } from "./javascript-recorder.mjs";

// Calls every operation of a partner from JavaScript and records each passed case.
export class JavaScriptConsumer {
    static async verify(partner, recorder) {
        recorder.run(JavaScriptCases.booleans, partner.nextBool, partner.echoBool, partner);
        recorder.run(JavaScriptCases.int8, partner.nextInt8, partner.echoInt8, partner);
        recorder.run(JavaScriptCases.int16, partner.nextInt16, partner.echoInt16, partner);
        recorder.run(JavaScriptCases.int32, partner.nextInt32, partner.echoInt32, partner);
        recorder.run(JavaScriptCases.int64, partner.nextInt64, partner.echoInt64, partner);
        recorder.run(JavaScriptCases.uint8, partner.nextUint8, partner.echoUint8, partner);
        recorder.run(JavaScriptCases.uint16, partner.nextUint16, partner.echoUint16, partner);
        recorder.run(JavaScriptCases.uint32, partner.nextUint32, partner.echoUint32, partner);
        recorder.run(JavaScriptCases.uint64, partner.nextUint64, partner.echoUint64, partner);
        recorder.run(JavaScriptCases.float32, partner.nextFloat32, partner.echoFloat32, partner);
        recorder.run(JavaScriptCases.float64, partner.nextFloat64, partner.echoFloat64, partner);
        recorder.run(JavaScriptCases.texts, partner.nextText, partner.echoText, partner);
        recorder.run(JavaScriptCases.bytes, partner.nextBytes, partner.echoBytes, partner);
        // Text without a UTF-8 form never reaches the provider, and a provider that returns it fails its call.
        const sent = JavaScriptRecorder.refuses(() => partner.echoText(JavaScriptCases.malformedText));
        const received = await JavaScriptRecorder.failure(() => partner.malformedText());
        recorder.require(sent && received !== PolyGlueStatus.Ok, "strings.string.invalid-encoding", "invalid-values");
    }
}
