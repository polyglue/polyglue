import { ObjectPartner, PolyGlueError } from "pairs";
import type { Counter, NamedCounter, Step } from "pairs";

import { TypeScriptCounter } from "./typescript-counter.mjs";
import { TypeScriptNamedCounter } from "./typescript-named-counter.mjs";

type OwnedStep = Step & { release?(): void };

// The partner that TypeScript implements for interface references and callbacks.
export class TypeScriptObjectPartner extends ObjectPartner {
  kept: OwnedStep | null = null;
  late: Step | null = null;

  createCounter(label: string, start: number): Counter {
    return new TypeScriptCounter(label, start);
  }

  createNamed(label: string, owner: string): NamedCounter {
    return new TypeScriptNamedCounter(label, owner);
  }

  echoCounter(counter: Counter): Counter {
    return counter;
  }

  echoNamed(counter: NamedCounter): Counter {
    return counter;
  }

  useCounter(counter: Counter, amount: number): string {
    return `${counter.label()}:${counter.add(amount)}`;
  }

  useNamed(counter: NamedCounter, amount: number): string {
    return `${counter.label()}:${counter.owner()}:${counter.add(amount)}`;
  }

  callScoped(step: Step): number {
    this.late = step;
    return step(1) + step(2) + step(3);
  }

  refusesLateStep(): boolean {
    return TypeScriptObjectPartner.refuses(TypeScriptObjectPartner.present(this.late));
  }

  keep(step: Step): void {
    this.kept = step;
  }

  callKept(value: number): number {
    return TypeScriptObjectPartner.present(this.kept)(value);
  }

  forget(): void {
    this.kept?.release?.();
    this.kept = null;
  }

  callOnce(step: Step, value: number): boolean {
    step(value);
    return TypeScriptObjectPartner.refuses(step);
  }

  createStep(amount: number): Step {
    return (value) => value + amount;
  }

  static present(step: Step | null): Step {
    if (step === null) {
      throw new Error("The TypeScript partner holds no step");
    }

    return step;
  }

  static refuses(step: Step): boolean {
    try {
      step(1);
    } catch (error) {
      return error instanceof PolyGlueError;
    }

    return false;
  }
}
