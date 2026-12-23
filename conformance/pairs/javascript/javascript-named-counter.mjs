import { JavaScriptCounter } from "./javascript-counter.mjs";

// A counter with an owner that JavaScript implements. The owner operation makes it a NamedCounter.
export class JavaScriptNamedCounter extends JavaScriptCounter {
  constructor(name, holder) {
    super(name, 0);
    this.holder = holder;
  }

  owner() {
    return this.holder;
  }
}
