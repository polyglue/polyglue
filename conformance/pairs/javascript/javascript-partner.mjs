import { JavaScriptCases } from "./javascript-cases.mjs";

// The partner that JavaScript implements as a class of its own.
export class JavaScriptPartner {
    nextBool(value) {
        return JavaScriptCases.follow(JavaScriptCases.booleans, value);
    }

    nextInt8(value) {
        return JavaScriptCases.follow(JavaScriptCases.int8, value);
    }

    nextInt16(value) {
        return JavaScriptCases.follow(JavaScriptCases.int16, value);
    }

    nextInt32(value) {
        return JavaScriptCases.follow(JavaScriptCases.int32, value);
    }

    nextInt64(value) {
        return JavaScriptCases.follow(JavaScriptCases.int64, value);
    }

    nextUint8(value) {
        return JavaScriptCases.follow(JavaScriptCases.uint8, value);
    }

    nextUint16(value) {
        return JavaScriptCases.follow(JavaScriptCases.uint16, value);
    }

    nextUint32(value) {
        return JavaScriptCases.follow(JavaScriptCases.uint32, value);
    }

    nextUint64(value) {
        return JavaScriptCases.follow(JavaScriptCases.uint64, value);
    }

    nextFloat32(value) {
        return JavaScriptCases.follow(JavaScriptCases.float32, value);
    }

    nextFloat64(value) {
        return JavaScriptCases.follow(JavaScriptCases.float64, value);
    }

    nextText(value) {
        return JavaScriptCases.follow(JavaScriptCases.texts, value);
    }

    nextBytes(value) {
        return JavaScriptCases.follow(JavaScriptCases.bytes, value);
    }

    echoBool(value) {
        return value;
    }

    echoInt8(value) {
        return value;
    }

    echoInt16(value) {
        return value;
    }

    echoInt32(value) {
        return value;
    }

    echoInt64(value) {
        return value;
    }

    echoUint8(value) {
        return value;
    }

    echoUint16(value) {
        return value;
    }

    echoUint32(value) {
        return value;
    }

    echoUint64(value) {
        return value;
    }

    echoFloat32(value) {
        return value;
    }

    echoFloat64(value) {
        return value;
    }

    echoText(value) {
        return value;
    }

    echoBytes(value) {
        return value;
    }

    malformedText() {
        return JavaScriptCases.malformedText;
    }
}
