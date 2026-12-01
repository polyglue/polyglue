function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

function throws(expected, action, description) {
    try {
        action();
    } catch (error) {
        check(expected(error), `${description}: received ${error}`);
        return;
    }

    throw new Error(description);
}

function sameItems(left, right) {
    return left.length === right.length && left.every((item, index) => Object.is(item, right[index]));
}

// The constants are exact, frozen values: int64 extremes stay BigInt, float bits and -0 are kept and lists cannot be changed.
function verifyConstants(api) {
    check(api.SMALLEST === -9223372036854775808n && api.LARGEST === 18446744073709551615n, "int64 constants differ");
    check(api.RATIO === Math.fround(0.1) && Object.is(api.NEGATIVE_ZERO, -0), "float constants differ");
    check(api.GREETING === "olá" && api.ENABLED === true, "text and bool constants differ");
    check(api.DEFAULT_MODE === api.Mode.Auto && api.WRITE_ACCESS === api.Access.Write, "enum and flags constants differ");
    check(sameItems(api.NAMES, ["a", "b"]) && sameItems(api.SAMPLES, [1, -2, 3]) && sameItems(api.MODES, [api.Mode.On, api.Mode.Off]), "collection constants differ");
    check([api.NAMES, api.SAMPLES, api.MODES].every(Object.isFrozen), "collection constants must be frozen");
    throws((error) => error instanceof TypeError, () => api.NAMES.push("c"), "a constant list must not change");
}

// JavaScript calls the C++ checker, so enum and flags lists and business results cross from C++.
function verifyNativeChecker(api, checker) {
    const { Access, Denial, Failure, Mode, PolyGlueError, PolyGlueStatus } = api;
    check(sameItems(checker.modes([Mode.On, Mode.Auto]), [Mode.Auto, Mode.On]), "enum list differs");
    check(sameItems(checker.access([Access.Read, Access.Remote]), [Access.Read, Access.Remote]), "flags list differs");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => checker.modes([Mode.On, 5]), "an undeclared enum element must be rejected");
    throws((error) => error instanceof PolyGlueError && error.status === PolyGlueStatus.InvalidArgument, () => checker.access([4]), "an undeclared flags bit must be rejected");

    const accepted = checker.login("ana");
    const denied = checker.login("bob");
    check(accepted.ok === true && accepted.value === 42 && Object.isFrozen(accepted), "a success result differs");
    check(denied.ok === false && denied.error === Denial.Locked, "a business error must arrive as a failure result, not an exception");

    const empty = checker.reset("");
    const reset = checker.reset("ana");
    check(empty.ok === false && empty.error instanceof Failure && empty.error.code === 7 && empty.error.detail === "empty user", "a record error differs");
    check(reset.ok === true && !("value" in reset), "a void success differs");
}

// C++ calls a JavaScript checker, so the same values cross from JavaScript, and a malformed result is a runtime error, never a business error.
function verifyJavaScriptChecker(api, bindings) {
    const { Denial, Failure, PolyGlueError, PolyGlueStatus } = api;
    const { Checker } = bindings;
    const checker = {
        modes: (input) => input.slice().reverse(),
        access: (input) => input,
        login: (user) => (user === "ana" ? { ok: true, value: 42 } : { ok: false, error: Denial.Expired }),
        reset: (user) => (user === "" ? { ok: false, error: new Failure(9, "no user") } : { ok: true }),
    };
    check(Checker.verify(checker) === 6, "C++ must accept the JavaScript checker");

    const malformed = { ...checker, login: () => ({ ok: "yes" }) };
    throws((error) => error instanceof PolyGlueError && error.status !== PolyGlueStatus.Ok, () => Checker.verify(malformed), "a malformed result must fail as a runtime error");

    const unknown = { ...checker, modes: () => [5] };
    throws((error) => error instanceof PolyGlueError, () => Checker.verify(unknown), "an undeclared enum element from JavaScript must fail");
}

export async function verifyInterop(createModule, api) {
    verifyConstants(api);

    const bindings = await api.loadBindings(createModule);
    const checker = bindings.Checker.create();

    try {
        verifyNativeChecker(api, checker);
    } finally {
        checker.close();
    }

    verifyJavaScriptChecker(api, bindings);
}
