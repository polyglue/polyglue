import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";
import { Reader } from "./reader.mjs";

const millisecondsPerDay = 86400000;
const nanosecondsPerMillisecond = 1000000;
const calendarDate = /^\d{4}-\d{2}-\d{2}$/;
const timeOfDay = /^([01]\d|2[0-3]):([0-5]\d)(?::([0-5]\d)(?:\.(\d{1,6}))?)?$/;

function epochDays(value) {
    if (typeof value !== "string" || !calendarDate.test(value)) {
        throw new TypeError("Expected a date string such as 2026-12-24");
    }

    const midnight = new Date(`${value}T00:00:00Z`);

    // JavaScript moves an impossible day such as 2026-02-30 into the next month, so the day must read back unchanged.
    if (Number.isNaN(midnight.getTime()) || midnight.toISOString().slice(0, 10) !== value || value.startsWith("0000")) {
        throw new RangeError("Expected a calendar date between 0001-01-01 and 9999-12-31");
    }

    return midnight.getTime() / millisecondsPerDay;
}

function microsecondsSinceMidnight(value) {
    const parts = typeof value === "string" ? timeOfDay.exec(value) : null;

    if (parts === null) {
        throw new TypeError("Expected a time string from 00:00 to 23:59:59.999999");
    }

    const [, hour, minute, second = "0", fraction = ""] = parts;
    return ((Number(hour) * 60 + Number(minute)) * 60 + Number(second)) * 1000000 + Number(fraction.padEnd(6, "0"));
}

function timeText(microseconds) {
    const text = new Date(Math.floor(microseconds / 1000)).toISOString().slice(11, 19);
    const fraction = microseconds % 1000000;
    return fraction === 0 ? text : `${text}.${String(fraction).padStart(6, "0")}`;
}

function epochMilliseconds(value) {
    if (!(value instanceof Date) || Number.isNaN(value.getTime())) {
        throw new TypeError("Expected a valid Date");
    }

    return value.getTime();
}

// A number of milliseconds keeps its whole part and rounds its fraction to the nearest nanosecond.
function nanoseconds(value) {
    if (typeof value !== "number" || !Number.isFinite(value)) {
        throw new TypeError("Expected a finite number of milliseconds");
    }

    const whole = Math.trunc(value);
    const exact = BigInt(whole) * BigInt(nanosecondsPerMillisecond) + BigInt(Math.round((value - whole) * nanosecondsPerMillisecond));

    if (BigInt.asIntN(64, exact) !== exact) {
        throw new RangeError("The duration is outside the 64-bit nanosecond range");
    }

    return exact;
}

// The decimal text gives the number nearest to the exact value, which is the literal an app writes for it.
function milliseconds(exact) {
    return Number(`${exact}e-6`);
}

export const date = Object.freeze({
    check(value) {
        epochDays(value);
        return value;
    },
    write: (writer, value) => writer.number("BigInt64", BigInt(epochDays(value))),
    read(reader) {
        const days = reader.number("BigInt64");
        Reader.require(days >= -719162n && days <= 2932896n);
        return new Date(Number(days) * millisecondsPerDay).toISOString().slice(0, 10);
    },
});

// A record keeps the canonical text, so 09:30 and 09:30:00 are equal.
export const time = Object.freeze({
    check: (value) => timeText(microsecondsSinceMidnight(value)),
    write: (writer, value) => writer.number("BigInt64", BigInt(microsecondsSinceMidnight(value))),
    read(reader) {
        const microseconds = reader.number("BigInt64");
        Reader.require(microseconds >= 0n && microseconds < 86400000000n);
        return timeText(Number(microseconds));
    },
});

export const timestamp = Object.freeze({
    check: (value) => new Date(epochMilliseconds(value)),
    copy: (value) => new Date(value),
    write: (writer, value) => writer.number("BigInt64", BigInt(epochMilliseconds(value)) * 1000n),
    // A Date holds whole milliseconds, so a finer instant takes the millisecond it falls in, also before 1970.
    read(reader) {
        const microseconds = reader.number("BigInt64");
        const remainder = microseconds % 1000n;
        const value = new Date(Number((microseconds - remainder) / 1000n) - (remainder < 0n ? 1 : 0));

        if (Number.isNaN(value.getTime())) {
            throw new PolyGlueError(PolyGlueStatus.ConversionFailed, { operation: "", phase: "conversion", message: "The timestamp is outside the range of a Date" });
        }

        return value;
    },
});

// A record keeps the number that native code would send back, so a duration finer than a nanosecond still equals the value that crossed.
export const duration = Object.freeze({
    check: (value) => milliseconds(nanoseconds(value)),
    write: (writer, value) => writer.number("BigInt64", nanoseconds(value)),
    read: (reader) => milliseconds(reader.number("BigInt64")),
});
