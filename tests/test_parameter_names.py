from pathlib import Path

from polyglue.compiler import Compiler

SOURCE = """
callback Visit(owner: int32, done: int32): bool;

interface Counter +cpp {
    tally(status: int32, statusValue: int32, result: int32): int32;
    locate(row: int32, column: int32): int32;
    static async mark(free: bool, operation: string): int32;
}
"""


def generate(tmp_path: Path, target: str, settings: str = "") -> Path:
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / target)
    return tmp_path / target


# A public C declaration shows the IDL names, and a name the declaration already uses takes a Value suffix until it is unique.
def test_c_declarations_use_idl_parameter_names_and_rename_only_collisions(tmp_path):
    header = (generate(tmp_path, "c") / "demo.h").read_text(encoding="utf-8")

    assert "static inline polyglue_status demo_counter_tally(polyglue_token owner, int32_t statusValue, int32_t statusValueValue, int32_t resultValue, int32_t *result, polyglue_error_details **details) {" in header
    assert "static inline polyglue_status demo_counter_locate(polyglue_token owner, int32_t row, int32_t column, int32_t *result, polyglue_error_details **details) {" in header
    assert "static inline polyglue_status demo_counter_mark_start_completion(uint8_t freeValue, polyglue_bytes_view operationValue, demo_counter_statics_mark_completion completion, void *user) {" in header
    assert "polyglue_status (POLYGLUE_CALL *tally)(void *cookie, int32_t statusValue, int32_t statusValueValue, int32_t resultValue, int32_t *result, polyglue_error_details **details);" in header


# A Swift method names each parameter after its label, or after the IDL name when the label is omitted, and copies it to its private name before any local.
def test_swift_parameters_show_idl_names_behind_their_labels(tmp_path):
    source = (generate(tmp_path, "swift", "targets:\n  swift:\n    argument_labels: {policy: omit_first}\n") / "demo.swift").read_text(encoding="utf-8")

    assert "    public func locate(_ row: Swift.Int32, column: Swift.Int32) throws -> Swift.Int32 {\n        let polyglueArg1 = row\n        let polyglueArg2 = column\n\n" in source
    assert "    public static func mark(_ free: Swift.Bool, operation: Swift.String) async throws -> Swift.Int32 {" in source
    assert "static func call(_ owner: polyglue_token, _ ownerValue: Swift.Int32, done: Swift.Int32) throws -> Swift.Bool {" in source
