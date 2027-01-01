from pathlib import Path

from swift_output import swift_text

from polyglue.compiler import Compiler

SOURCE = """
callback Visit(owner: int32, done: int32): bool;

record Mark {
    id: int32;
    configure: string;
    limit: int32 = 5;
}

interface Counter +cpp {
    tally(status: int32, statusValue: int32, result: int32): int32;
    locate(row: int32, column: int32): int32;
    note(error: string, errorValue: string): void;
    static async mark(free: bool, operation: string): int32;
}
"""


def generate(tmp_path: Path, target: str, settings: str = "") -> Path:
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{settings}", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(SOURCE, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / target)
    return tmp_path / target


# A public C or C++ declaration shows the IDL names, and a name the declaration already uses takes a Value suffix until it is unique.
def test_c_and_cpp_declarations_use_idl_parameter_names_and_rename_only_collisions(tmp_path):
    source = "interface Counter +c +cpp { tally(status: int32, result: int32, resultValue: int32, self: string): int32; static async mark(free: bool, operation: string, completion: string): int32; note(completion: string): void; }"
    (tmp_path / "module.yaml").write_text("module: {name: demo}\nsources: [demo.idl]\n", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    Compiler.from_file(tmp_path / "module.yaml").generate("cpp", tmp_path / "out")
    header = (tmp_path / "out/c/demo/counter.h").read_text(encoding="utf-8")
    cpp = (tmp_path / "out/cpp/demo/Counter.hpp").read_text(encoding="utf-8")
    bridge = (tmp_path / "out/c/internal/demo/counter.cpp").read_text(encoding="utf-8")

    assert "demo_counter_tally(demo_counter_ref self, int32_t status, int32_t resultValue, int32_t resultValueValue, polyglue_bytes_view selfValue, int32_t *result, polyglue_error_details **details);" in header
    assert "polyglue_status (*tally)(void *cookie, int32_t status, int32_t resultValue, int32_t resultValueValue, polyglue_bytes_view selfValue, polyglue_reply *reply," in header
    assert "demo_counter_mark(uint8_t free, polyglue_bytes_view operationValue, polyglue_bytes_view completionValue, polyglue_token *operation, polyglue_error_details **details);" in header

    # Only an async method of C++ has a parameter of its own.
    assert "tally(std::int32_t status, std::int32_t result, std::int32_t resultValue, std::string self) = 0;" in cpp and "virtual void note(std::string completion) = 0;" in cpp
    assert "static void mark(bool free, std::string operation, std::string completionValue, polyglue::Completion<std::int32_t> completion);" in cpp
    assert "std::move(completion), nullptr, free, operation, completionValue);" in bridge


# A Swift method names each parameter after its label, or after the IDL name when the label is omitted, and copies it to its private name before any local.
def test_swift_parameters_show_idl_names_behind_their_labels(tmp_path):
    source = swift_text(generate(tmp_path, "swift", "targets:\n  swift:\n    argument_labels: {policy: omit_first}\n"))

    assert "    public func locate(_ row: Int32, column: Int32) throws -> Int32 {" in source
    assert "    public static func mark(_ free: Bool, operation: String) async throws -> Int32 {" in source
    assert "    static func mark(_ free: Bool, operation operationValue: String) async throws -> Int32 {" in source
