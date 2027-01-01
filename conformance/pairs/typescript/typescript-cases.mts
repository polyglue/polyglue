import { TypeScriptEquality } from "./typescript-equality.mjs";

export type Table<T> = ReadonlyArray<readonly [name: string, value: T]>;

// The case values of TypeScript, written apart from those of every other host.
export class TypeScriptCases {
    static readonly booleans: Table<boolean> = [
        ["scalars.bool.false", false],
        ["scalars.bool.true", true],
    ];
    static readonly int8: Table<number> = [
        ["scalars.int8.minimum", -128],
        ["scalars.int8.maximum", 127],
        ["scalars.int8.zero", 0],
    ];
    static readonly int16: Table<number> = [
        ["scalars.int16.minimum", -32768],
        ["scalars.int16.maximum", 32767],
        ["scalars.int16.zero", 0],
    ];
    static readonly int32: Table<number> = [
        ["scalars.int32.minimum", -2147483648],
        ["scalars.int32.maximum", 2147483647],
        ["scalars.int32.zero", 0],
    ];
    static readonly int64: Table<bigint> = [
        ["scalars.int64.minimum", -9223372036854775808n],
        ["scalars.int64.maximum", 9223372036854775807n],
        ["scalars.int64.zero", 0n],
    ];
    static readonly uint8: Table<number> = [
        ["scalars.uint8.minimum", 0],
        ["scalars.uint8.maximum", 255],
        ["scalars.uint8.zero", 0],
    ];
    static readonly uint16: Table<number> = [
        ["scalars.uint16.minimum", 0],
        ["scalars.uint16.maximum", 65535],
        ["scalars.uint16.zero", 0],
    ];
    static readonly uint32: Table<number> = [
        ["scalars.uint32.minimum", 0],
        ["scalars.uint32.maximum", 4294967295],
        ["scalars.uint32.zero", 0],
    ];
    static readonly uint64: Table<bigint> = [
        ["scalars.uint64.minimum", 0n],
        ["scalars.uint64.maximum", 18446744073709551615n],
        ["scalars.uint64.zero", 0n],
    ];
    static readonly float32: Table<number> = [
        ["scalars.float32.negative-zero", -0],
        ["scalars.float32.nan", Number.NaN],
        ["scalars.float32.infinity", Number.POSITIVE_INFINITY],
        ["scalars.float32.subnormal", 2 ** -149],
        ["scalars.float32.maximum", (2 - 2 ** -23) * 2 ** 127],
    ];
    static readonly float64: Table<number> = [
        ["scalars.float64.negative-zero", -0],
        ["scalars.float64.nan", Number.NaN],
        ["scalars.float64.infinity", Number.POSITIVE_INFINITY],
        ["scalars.float64.subnormal", Number.MIN_VALUE],
        ["scalars.float64.maximum", Number.MAX_VALUE],
    ];
    // The accents of the word are separate code points, so a host that normalizes text fails.
    static readonly texts: Table<string> = [
        ["strings.string.empty", ""],
        ["strings.string.unicode", "Ac\u0327a\u0303o \u6771\u4eac \u{1f389}"],
        ["strings.string.embedded-nul", "a\0b"],
    ];
    static readonly bytes: Table<Uint8Array> = [
        ["strings.bytes.empty", new Uint8Array()],
        ["strings.bytes.embedded-nul", Uint8Array.of(0, 1, 0, 255)],
        ["strings.bytes.large", Uint8Array.from({ length: 1 << 20 }, (_, index) => (index * 31) % 251)],
    ];
    // A surrogate without its pair has no UTF-8 form.
    static readonly malformedText = "a\ud800b";

    // The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
    static follow<T>(table: Table<T>, value: T): T {
        const index = table.findIndex(([, known]) => TypeScriptEquality.same(known, value));
        const next = table[(index + 1) % table.length];

        if (index < 0 || next === undefined) {
            throw new RangeError("TypeScript received a value that is not a case");
        }

        return next[1];
    }
}
