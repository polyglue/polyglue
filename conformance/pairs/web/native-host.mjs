import { Roster } from "../generated/js/pairs.mjs";

// The actions of a host inside the app binary, which the roster runs by name.
export class NativeHost {
    constructor(name) {
        this.name = name;
    }

    join() {
        return this.run("join", this.name);
    }

    verify(provider) {
        return this.run("verify", provider);
    }

    attach() {
        return this.run("attach", this.name);
    }

    meet(provider) {
        return this.run("meet", provider);
    }

    detach() {
        return this.run("detach", this.name);
    }

    miss(provider) {
        return this.run("miss", provider);
    }

    async run(action, other) {
        if (!(await Roster.run(this.name, action, other))) {
            throw new Error(`${this.name} did not finish ${action} with ${other}`);
        }
    }
}
