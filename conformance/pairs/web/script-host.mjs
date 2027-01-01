// The actions of a JavaScript or TypeScript host, whose class lives in the page.
export class ScriptHost {
    misses = new Map();

    constructor(name, runtime) {
        this.name = name;
        this.runtime = runtime;
    }

    join() {
        this.runtime.join(this.name);
    }

    verify(provider) {
        return this.runtime.verify(provider);
    }

    meet(provider) {
        this.misses.set(provider, this.runtime.meet(provider));
    }

    miss(provider) {
        return this.misses.get(provider)();
    }
}
