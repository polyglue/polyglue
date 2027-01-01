import { JavaScriptEquality } from "./javascript-equality.mjs";

// The case values of JavaScript, written apart from those of every other host. A case has a name and a value.
export class JavaScriptCases {
    static booleans = Object.entries({ "scalars.bool.false": false, "scalars.bool.true": true });
    static int8 = JavaScriptCases.integers("int8", 8, true);
    static int16 = JavaScriptCases.integers("int16", 16, true);
    static int32 = JavaScriptCases.integers("int32", 32, true);
    static int64 = JavaScriptCases.integers("int64", 64, true);
    static uint8 = JavaScriptCases.integers("uint8", 8, false);
    static uint16 = JavaScriptCases.integers("uint16", 16, false);
    static uint32 = JavaScriptCases.integers("uint32", 32, false);
    static uint64 = JavaScriptCases.integers("uint64", 64, false);
    static float32 = JavaScriptCases.floats("float32", Math.fround(1.401298464324817e-45), Math.fround(3.4028234663852886e38));
    static float64 = JavaScriptCases.floats("float64", 5e-324, 1.7976931348623157e308);
    // The accents of the word are separate code points, so a host that normalizes text fails.
    static texts = Object.entries({ "strings.string.empty": "", "strings.string.unicode": "Ac\u0327a\u0303o \u6771\u4eac \ud83c\udf89", "strings.string.embedded-nul": "a\u0000b" });
    static bytes = Object.entries({ "strings.bytes.empty": new Uint8Array(0), "strings.bytes.embedded-nul": new Uint8Array([0x00, 0x01, 0x00, 0xff]), "strings.bytes.large": new Uint8Array(1048576).map((_, index) => (index * 31) % 251) });
    // The second half of a pair without its first half has no UTF-8 form.
    static malformedText = "a\udc00b";

    // Integers of 64 bits are bigints and the others are numbers.
    static integers(id, width, signed) {
        const values = signed ? [-(2n ** BigInt(width - 1)), 2n ** BigInt(width - 1) - 1n, 0n] : [0n, 2n ** BigInt(width) - 1n, 0n];
        const [minimum, maximum, zero] = width === 64 ? values : values.map(Number);
        return Object.entries({ [`scalars.${id}.minimum`]: minimum, [`scalars.${id}.maximum`]: maximum, [`scalars.${id}.zero`]: zero });
    }

    static floats(id, subnormal, maximum) {
        return Object.entries({ [`scalars.${id}.negative-zero`]: -0, [`scalars.${id}.nan`]: NaN, [`scalars.${id}.infinity`]: Infinity, [`scalars.${id}.subnormal`]: subnormal, [`scalars.${id}.maximum`]: maximum });
    }

    // The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
    static follow(cases, value) {
        const index = cases.findIndex(([, known]) => JavaScriptEquality.same(known, value));

        if (index < 0) {
            throw new RangeError("JavaScript received a value that is not a case");
        }

        return cases[(index + 1) % cases.length][1];
    }
}
