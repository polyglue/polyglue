import { NamedCounter } from "../generated/js/pairs.mjs";

// A counter with an owner that TypeScript implements.
export class TypeScriptNamedCounter extends NamedCounter {
    readonly name: string;
    readonly holder: string;
    total = 0;

    constructor(name: string, holder: string) {
        super();
        this.name = name;
        this.holder = holder;
    }

    label(): string {
        return this.name;
    }

    owner(): string {
        return this.holder;
    }

    add(amount: number): number {
        this.total += amount;
        return this.total;
    }
}
