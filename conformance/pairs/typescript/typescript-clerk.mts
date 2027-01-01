import { Clerk } from "../generated/js/pairs.mjs";

// The clerk that TypeScript implements.
export class TypeScriptClerk extends Clerk {
    readonly number: number;

    constructor(number: number) {
        super();
        this.number = number;
    }

    name(): string {
        return `typescript:${this.number}`;
    }
}
