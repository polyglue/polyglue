// Lets one waiting call go for every opening, which can also come first.
export class TypeScriptGate {
    readonly waiting: Array<() => void> = [];
    openings = 0;

    open(): void {
        const next = this.waiting.shift();

        if (next === undefined) {
            this.openings += 1;
            return;
        }

        next();
    }

    passed(): Promise<void> {
        if (this.openings > 0) {
            this.openings -= 1;
            return Promise.resolve();
        }

        return new Promise((resolve) => this.waiting.push(resolve));
    }
}
