import { Counter } from "../generated/js/pairs.mjs";

// A counter that TypeScript implements.
export class TypeScriptCounter extends Counter {
    readonly name: string;
    total: number;

    constructor(name: string, start: number) {
        super();
        this.name = name;
        this.total = start;
    }

    label(): string {
        return this.name;
    }

    add(amount: number): number {
        this.total += amount;
        return this.total;
    }
}
