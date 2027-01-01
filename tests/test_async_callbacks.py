from pathlib import Path

import pytest
from swift_output import swift_text

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = (
    "async callback Approve(done: int64, total: int64): bool; "
    "async callback Finished(): void; "
    "callback Label(value: string): string; "
    "async callback Settle(clock: Clock, label: Label): Label; "
    "record Review { name: string; approve: Approve; finished: optional<Finished>; } "
    "interface Clock { now(): int64; } "
    "interface Reviewer +cpp { "
    "async upload(size: int64, approve: Approve): int64; "
    "begin(approve: Approve, finished: optional<Finished>): void; "
    'keep(@ownership("retained") approve: Approve): void; '
    "approver(limit: int64): Approve; "
    "async review(review: Review): bool; "
    "async settle(settle: Settle): string; "
    "} "
    "interface Desk { async consult(approve: Approve): bool; }"
)


def generate(tmp_path: Path, target: str, source: str = SOURCE, options: str = "{}") -> Path:
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text(f"module: {{name: demo}}\nsources: [demo.idl]\ntargets:\n  {target}: {options}\n", encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate(target, tmp_path / target)
    return tmp_path / target


def read(folder: Path, name: str) -> str:
    # The bridge has files with the same names as the public ones, so a test names their folder.
    hidden = {"support"} if "/" in name else {"support", "bridge", "internal"}
    found = [path for path in folder.rglob(name) if not hidden & set(path.relative_to(folder).parts)]
    assert len(found) == 1, (name, found)
    return found[0].read_text(encoding="utf-8")


def test_swift_async_callback_escapes_from_the_call_that_receives_it(tmp_path):
    source = swift_text(generate(tmp_path, "swift"))

    assert "public typealias Approve = @Sendable (Int64, Int64) async throws -> Bool\n" in source
    assert "public func begin(approve: @escaping Approve, finished: Finished?) throws" in source
    assert "ApproveBridge.begin(cookie, completion, details, Bridge.Bool.self) { function in" in source


# A suspend function type also takes the continuation, so it erases to the function type of one more parameter.
def test_kotlin_overloads_count_the_continuation_of_an_async_callback(tmp_path):
    source = 'async callback Later(value: int32): bool; callback Now(value: int32, unit: string): bool; interface Meter +cpp { @kotlin.name("ask") later(check: Later): void; @kotlin.name("ask") now(check: Now): void; }'

    with pytest.raises(SemanticError) as raised:
        generate(tmp_path, "kotlin", source)

    assert raised.value.code in {"KOTLIN_NAME_COLLISION", "NATIVE_NAME_COLLISION"}


# A naming policy renames the operation of a proxy, while a delegate always runs through Invoke.
def test_a_method_suffix_reaches_the_generated_proxies_only(tmp_path):
    csharp = generate(tmp_path, "csharp")

    assert "public delegate Task<bool> Approve(long done, long total, CancellationToken cancellationToken = default);" in read(csharp, "Approve.cs")
    assert "request.Follow(callback(" in read(csharp, "Approve.cs")


# A parameter hides a field or a local of the generated code with the same name, so the code names its own by another way.
def test_arguments_may_carry_the_names_of_generated_members(tmp_path):
    source = "async callback Ask(providers: int32, storedOwner: int32): bool; interface Gate +cpp { async ask(storedOwner: int32, context: string, func: Ask): bool; }"

    assert "writer => { writer.Write(storedOwner); writer.Write(context); writer.Write(func); }" in read(generate(tmp_path, "csharp", source), "Gate.cs")
    assert "func ask(storedOwner storedOwnerValue: Int32, context: String, func: @escaping" in swift_text(generate(tmp_path, "swift", source))


# A synchronous and an async callback of one signature are different contracts, so neither stands for the other.
def test_an_async_callback_has_a_contract_of_its_own(tmp_path):
    contracts = []

    for kind in ("callback", "async callback"):
        (tmp_path / "demo.idl").write_text(f"{kind} Check(level: int32): bool; interface Meter +cpp {{ measure(check: Check): void; }}", encoding="utf-8")
        (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
        plan = Compiler.from_file(tmp_path / "module.yaml").lowered("cpp", ("demo",))
        contracts.append(next(interface.contract for interface in plan.interfaces if interface.callback))

    assert contracts[0] != contracts[1]
