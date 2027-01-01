import { PolyGlueError, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Roster } from "../generated/js/pairs.mjs";

import { JavaScriptCases } from "./javascript-cases.mjs";
import { JavaScriptEquality } from "./javascript-equality.mjs";

// Compares the answers of one partner and records each passed case.
export class JavaScriptRecorder {
    constructor(provider) {
        this.provider = provider;
    }

    run(cases, next, echo, partner) {
        for (const [name, value] of cases) {
            this.require(JavaScriptEquality.same(next.call(partner, value), JavaScriptCases.follow(cases, value)), name, "input-output");
            this.require(JavaScriptEquality.same(echo.call(partner, value), value), name, "round-trip");
        }
    }

    // A name that starts with a hyphen belongs to a value that is only checked, because its case has one more value after it.
    require(condition, name, usage) {
        if (!condition) {
            throw new Error(`${name} ${usage} javascript->${this.provider} returned another value`);
        }

        if (!name.startsWith("-")) {
            Roster.passed(name, usage, "javascript", this.provider);
        }
    }

    // Returns the status of the PolyGlueError that the operation throws or that its promise rejects with.
    static async failure(operation) {
        try {
            await operation();
            return PolyGlueStatus.Ok;
        } catch (error) {
            if (error instanceof PolyGlueError) {
                return error.status;
            }

            throw error;
        }
    }

    // Reports whether the generated code itself refuses a value of the caller.
    static refuses(operation) {
        try {
            operation();
            return false;
        } catch (error) {
            return error instanceof TypeError || error instanceof RangeError || error.status === PolyGlueStatus.InvalidArgument;
        }
    }

    static turn(milliseconds = 1) {
        return new Promise((resolve) => setTimeout(resolve, milliseconds));
    }

    // Waits up to ten seconds until the condition holds.
    static async becomes(condition) {
        for (const end = performance.now() + 10000; performance.now() < end; await JavaScriptRecorder.turn()) {
            if (condition()) {
                return true;
            }
        }

        return false;
    }
}
