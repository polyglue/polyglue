from pathlib import Path

from polyglue.compiler import Compiler

CALLBACKS = (
    "callback Progress(done: int64, total: int64): bool; callback Label(value: string): string; "
    'interface Downloader +cpp { run(size: int64, progress: Progress): int64; keep(@ownership("retained") progress: Progress): void; once(@ownership("one-shot") label: Label, text: string): string; } '
    'interface Uploader +swift { send(progress: Progress, label: Label): int64; keep(@ownership("retained") progress: Progress): void; }'
)


def generate(tmp_path: Path, source: str) -> str:
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(config).generate("swift", tmp_path / "swift")
    return (tmp_path / "swift/polyglue-native.swift").read_text(encoding="utf-8")


def test_swift_callbacks_are_closures_that_escape_only_when_retained(tmp_path):
    source = generate(tmp_path, CALLBACKS)

    assert "public func run(size polyglueArg1: Swift.Int64, progress polyglueArg2: (Swift.Int64, Swift.Int64) throws -> Swift.Bool) throws -> Swift.Int64 {" in source
    assert "public func keep(progress polyglueArg1: @escaping @Sendable (Swift.Int64, Swift.Int64) throws -> Swift.Bool) throws {" in source
    assert "public func once(label polyglueArg1: (Swift.String) throws -> Swift.String, text polyglueArg2: Swift.String) throws -> Swift.String {" in source
    assert "func send(progress: (Swift.Int64, Swift.Int64) throws -> Swift.Bool, label: (Swift.String) throws -> Swift.String) throws -> Swift.Int64" in source
    assert "func keep(progress: @escaping @Sendable (Swift.Int64, Swift.Int64) throws -> Swift.Bool) throws" in source
    assert "public protocol Progress" not in source and "public protocol Label" not in source


def test_a_scoped_swift_closure_is_lent_without_escaping_and_cleared_after_the_call(tmp_path):
    source = generate(tmp_path, CALLBACKS)
    scoped = source[source.index("public func run(") : source.index("public func keep(")]
    retained = source[source.index("public func keep(") : source.index("public func once(")]

    assert "return try withoutActuallyEscaping(polyglueArg2) { (polyglueArg2) throws -> Swift.Int64 in" in scoped
    assert "defer { polyglueClosure2.function = nil }" in scoped
    assert "polyglue_demo_call_downloader_run(owner, polyglueArg1, polyglueLent2.borrow(), &result, &polyglueDetails)" in scoped
    assert "withoutActuallyEscaping" not in retained and ".function = nil" not in retained
    assert "let polyglueLent1 = try polyglue_swift_polyglue_demo_callback_progress_lend(polyglueClosure1)" in retained


def test_two_scoped_swift_closures_nest_their_lending(tmp_path):
    source = generate(tmp_path, "callback Progress(done: int64): bool; interface Pair +cpp { both(first: Progress, second: Progress): void; }")
    method = source[source.index("public func both(") :]

    assert method.index("try withoutActuallyEscaping(polyglueArg1)") < method.index("try withoutActuallyEscaping(polyglueArg2)")
    assert "polyglue_demo_call_pair_both(owner, polyglueLent1.borrow(), polyglueLent2.borrow(), &polyglueDetails)" in method


def test_native_callbacks_reach_a_swift_implementation_as_closures_over_their_reference(tmp_path):
    source = generate(tmp_path, CALLBACKS)

    assert "let value = try provider.send(progress: polyglue_swift_polyglue_demo_callback_progress_scoped(arg1), label: polyglue_swift_polyglue_demo_callback_label_scoped(arg2))" in source
    assert "try provider.keep(progress: try polyglue_swift_polyglue_demo_callback_progress_retained(arg1))" in source
    assert "let reference = try PolyGlueSupport.Provider(retaining: owner)" in source
    assert "static func call(_ owner: polyglue_token, done polyglueArg1: Swift.Int64, total polyglueArg2: Swift.Int64) throws -> Swift.Bool {" in source
    assert "guard let function = polyglue_swift_polyglue_demo_callback_progress_Storage.fromCookie(cookie).function else {\n        return POLYGLUE_STALE_HANDLE\n    }" in source
    assert "return PolyGlueSupport.Values.withView(value) { native in\n            submit(resultCookie, native)\n        }" in source
