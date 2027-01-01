import { NamedCounter } from "../generated/js/pairs.mjs";

// A counter with an owner that JavaScript implements. It extends the class of its interface, so it is still an instance of it when it comes back as a Counter.
export class JavaScriptNamedCounter extends NamedCounter {
    constructor(name, holder) {
        super();
        this.name = name;
        this.holder = holder;
        this.total = 0;
    }

    label() {
        return this.name;
    }

    add(amount) {
        return (this.total += amount);
    }

    owner() {
        return this.holder;
    }
}
