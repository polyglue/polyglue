// The classes the IDL names for JavaScript. Native code creates each one the first time it calls its empty service slot.
export class JsClock {
    static created = 0;

    constructor() {
        JsClock.created += 1;
    }

    // The reading counts the clocks created so far, so the check proves native code created exactly one.
    now() {
        return BigInt(JsClock.created);
    }
}

export class JsAlarm {
    constructor() {
        throw new Error("the alarm has no speaker");
    }

    ring() {
        return "ring";
    }
}
