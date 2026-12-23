import { PolyGlueError } from "./polyglue-error.mjs";
import { PolyGlueStatus } from "./polyglue-status.mjs";

const minimumDays = -719162;
const maximumDays = 2932896;
const instances = new WeakSet();
const classKey = globalThis.Symbol.for("polyglue.date-class");

// A calendar date in the proleptic Gregorian calendar, years 0001 to 9999. It is never a local-midnight instant, so no time zone changes its day. Every module of an app has its own support copy, so the first one defines the class for all of them, and a date of one module crosses through another.
globalThis[classKey] ??= class PolyGlueDate {
    #epochDays;

    constructor(year, month, day) {
        if (!Number.isInteger(year) || !Number.isInteger(month) || !Number.isInteger(day) || year < 1 || year > 9999 || month < 1 || month > 12 || day < 1 || day > PolyGlueDate.daysInMonth(year, month)) {
            throw new RangeError("Expected a calendar date between 0001-01-01 and 9999-12-31");
        }

        this.#epochDays = PolyGlueDate.daysFromCivil(year, month, day);
        instances.add(this);
        Object.freeze(this);
    }

    static fromEpochDays(days) {
        if (!Number.isInteger(days) || days < minimumDays || days > maximumDays) {
            throw new RangeError("Expected epoch days between 0001-01-01 and 9999-12-31");
        }

        const [year, month, day] = PolyGlueDate.civilFromDays(days);
        return new PolyGlueDate(year, month, day);
    }

    get epochDays() {
        return this.#epochDays;
    }

    get year() {
        return PolyGlueDate.civilFromDays(this.#epochDays)[0];
    }

    get month() {
        return PolyGlueDate.civilFromDays(this.#epochDays)[1];
    }

    get day() {
        return PolyGlueDate.civilFromDays(this.#epochDays)[2];
    }

    equals(other) {
        return other instanceof PolyGlueDate && other.epochDays === this.#epochDays;
    }

    hashCode() {
        return this.#epochDays;
    }

    toString() {
        const [year, month, day] = PolyGlueDate.civilFromDays(this.#epochDays);
        return `${String(year).padStart(4, "0")}-${String(month).padStart(2, "0")}-${String(day).padStart(2, "0")}`;
    }

    static require(value) {
        if (!instances.has(value)) {
            throw new TypeError("Expected a PolyGlueDate");
        }

        return value;
    }

    // A word from native code outside the calendar range is a malformed value, not a caller error.
    static decode(word) {
        const days = BigInt.asIntN(64, word);

        if (days < BigInt(minimumDays) || days > BigInt(maximumDays)) {
            throw new PolyGlueError(PolyGlueStatus.InvalidDescriptor);
        }

        return PolyGlueDate.fromEpochDays(Number(days));
    }

    static daysInMonth(year, month) {
        if (month === 2) {
            return (year % 4 === 0 && year % 100 !== 0) || year % 400 === 0 ? 29 : 28;
        }

        return [4, 6, 9, 11].includes(month) ? 30 : 31;
    }

    static daysFromCivil(year, month, day) {
        const shifted = month <= 2 ? year - 1 : year;
        const era = Math.floor(shifted / 400);
        const yearOfEra = shifted - era * 400;
        const dayOfYear = Math.floor((153 * (month + (month > 2 ? -3 : 9)) + 2) / 5) + day - 1;
        const dayOfEra = yearOfEra * 365 + Math.floor(yearOfEra / 4) - Math.floor(yearOfEra / 100) + dayOfYear;
        return era * 146097 + dayOfEra - 719468;
    }

    static civilFromDays(days) {
        const shifted = days + 719468;
        const era = Math.floor(shifted / 146097);
        const dayOfEra = shifted - era * 146097;
        const yearOfEra = Math.floor((dayOfEra - Math.floor(dayOfEra / 1460) + Math.floor(dayOfEra / 36524) - Math.floor(dayOfEra / 146096)) / 365);
        const dayOfYear = dayOfEra - (365 * yearOfEra + Math.floor(yearOfEra / 4) - Math.floor(yearOfEra / 100));
        const monthIndex = Math.floor((5 * dayOfYear + 2) / 153);
        const day = dayOfYear - Math.floor((153 * monthIndex + 2) / 5) + 1;
        const month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
        return [yearOfEra + era * 400 + (month <= 2 ? 1 : 0), month, day];
    }
};

export const PolyGlueDate = globalThis[classKey];
