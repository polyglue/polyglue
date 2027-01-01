// The clerk that JavaScript implements.
export class JavaScriptClerk {
    constructor(number) {
        this.number = number;
    }

    name() {
        return "javascript:" + this.number;
    }
}
