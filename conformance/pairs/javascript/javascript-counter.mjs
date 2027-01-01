// A counter that JavaScript implements.
export class JavaScriptCounter {
    constructor(name, total) {
        this.name = name;
        this.total = total;
    }

    label() {
        return this.name;
    }

    add(amount) {
        return (this.total += amount);
    }
}
