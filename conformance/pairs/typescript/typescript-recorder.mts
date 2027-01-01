import { PolyGlueError, PolyGlueStatus } from "../generated/support/wasm/polyglue.mjs";
import { Roster } from "../generated/js/pairs.mjs";

import { TypeScriptCases } from "./typescript-cases.mjs";
import type { Table } from "./typescript-cases.mjs";
import { TypeScriptEquality } from "./typescript-equality.mjs";

// Compares the answers of one partner and records each passed case.
export class TypeScriptRecorder {
    readonly provider: string;

    constructor(provider: string) {
        this.provider = provider;
    }

    run<T>(table: Table<T>, next: (value: T) => T, echo: (value: T) => T): void {
        for (const [name, value] of table) {
            this.require(TypeScriptEquality.same(next(value), TypeScriptCases.follow(table, value)), name, "input-output");
            this.require(TypeScriptEquality.same(echo(value), value), name, "round-trip");
        }
    }

    require(condition: boolean, name: string, usage: string): void {
        if (!condition) {
            throw new Error(`${name} ${usage} typescript->${this.provider} returned another value`);
        }

        // A value without a name is only checked, because its case has one more value after it.
        if (name !== "") {
            Roster.passed(name, usage, "typescript", this.provider);
        }
    }

    static failure(operation: () => unknown): PolyGlueStatus {
        try {
            operation();
        } catch (error) {
            return TypeScriptRecorder.statusOf(error);
        }

        return PolyGlueStatus.Ok;
    }

    static async asyncFailure(operation: Promise<unknown>): Promise<PolyGlueStatus> {
        try {
            await operation;
        } catch (error) {
            return TypeScriptRecorder.statusOf(error);
        }

        return PolyGlueStatus.Ok;
    }

    // Reports whether the generated code itself refuses a value of the caller.
    static refuses(operation: () => unknown): boolean {
        try {
            operation();
        } catch (error) {
            return error instanceof TypeError || error instanceof RangeError || TypeScriptRecorder.statusOf(error) === PolyGlueStatus.InvalidArgument;
        }

        return false;
    }

    static pause(milliseconds: number): Promise<void> {
        return new Promise((resolve) => setTimeout(resolve, milliseconds));
    }

    // Waits up to ten seconds until the condition holds.
    static async becomes(condition: () => boolean): Promise<boolean> {
        const end = Date.now() + 10_000;

        while (!condition()) {
            if (Date.now() > end) {
                return false;
            }

            await TypeScriptRecorder.pause(1);
        }

        return true;
    }

    private static statusOf(error: unknown): PolyGlueStatus {
        if (error instanceof PolyGlueError) {
            return error.status;
        }

        throw error;
    }
}
