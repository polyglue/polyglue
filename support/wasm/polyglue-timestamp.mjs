const maximumMilliseconds = 8640000000000000n;

// A timestamp is a bigint of UTC microseconds. These conversions to JavaScript Date never round, so a value finer than a millisecond fails instead of moving.
export class PolyGlueTimestamp {
    static fromDate(date) {
        if (!(date instanceof Date) || !Number.isFinite(date.getTime())) {
            throw new TypeError("Expected a valid Date");
        }

        return BigInt(date.getTime()) * 1000n;
    }

    static toDate(microseconds) {
        if (typeof microseconds !== "bigint" || BigInt.asIntN(64, microseconds) !== microseconds) {
            throw new TypeError("Expected a 64-bit bigint of microseconds");
        }

        if (microseconds % 1000n !== 0n) {
            throw new RangeError("A Date holds whole milliseconds, so this timestamp would lose precision");
        }

        const milliseconds = microseconds / 1000n;

        if (milliseconds > maximumMilliseconds || milliseconds < -maximumMilliseconds) {
            throw new RangeError("The timestamp is outside the range of a Date");
        }

        return new Date(Number(milliseconds));
    }
}
