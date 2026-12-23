import pytest

from polyglue.annotation_validation import validate_annotations
from polyglue.semantic_error import SemanticError
from polyglue.source_parser import parse_source


def check(source: str) -> None:
    validate_annotations((parse_source(source, "main.idl", ("app",)),))


def test_catalog_annotations_pass_on_their_positions_for_every_target():
    check(
        """
        @deprecated("Use Account") @swift.name("Person") @kotlin.name("Person") @platform.apple(ios: "17.0", macos: "14")
        record User { @c.name("user_id") @cpp.name("userId") id: int64; }
        @javascript.name("Mode") enum Mode { @dart.name("ready") Ready = 1 }
        variant Reply { @objc.name("PolyGlueText") Text: string; }
        @thread("main") @swift.main_actor
        interface Service { @objc.selector("runWith:") @platform.apple(visionos: "1.0.1") run(@swift.label("_") @ownership("retained") done: Done): void; }
        callback Done(@python.name("value") @csharp.name("Value") @java.name("value") @typescript.name("value") value: int32): void;
        @c.name("max_users") const Max: int32 = 1;
        """
    )


@pytest.mark.parametrize(
    ("source", "code", "message"),
    [
        ("@custom.name record User { id: int64; }", "ANNOTATION_UNKNOWN", "Unknown annotation: @custom.name"),
        ('record User { @thread("main") id: int64; }', "ANNOTATION_PLACEMENT", "@thread is not allowed on a field"),
        ('enum Mode { @ownership("retained") Ready = 1 }', "ANNOTATION_PLACEMENT", "@ownership is not allowed on a enum member"),
        ('@swift.name("A") @swift.name("B") record User { id: int64; }', "ANNOTATION_DUPLICATE", "@swift.name is repeated"),
        ('interface Service { @swift.main_actor("yes") run(): void; }', "ANNOTATION_ARGUMENTS", "@swift.main_actor takes no arguments"),
        ("record User { @cpp.name id: int64; }", "ANNOTATION_ARGUMENTS", "@cpp.name takes one string argument"),
        ('record User { @cpp.name(value: "x") id: int64; }', "ANNOTATION_ARGUMENTS", "@cpp.name takes one string argument"),
        ('record User { @cpp.name("") id: int64; }', "ANNOTATION_ARGUMENTS", "@cpp.name expects a nonempty string"),
        ('callback Done(): void; interface Service { run(@ownership("borrowed") done: Done): void; }', "ANNOTATION_ARGUMENTS", '@ownership expects "one-shot", "retained", "scoped"'),
        ('@platform.apple("17.0") record User { id: int64; }', "ANNOTATION_ARGUMENTS", "@platform.apple takes distinct named platforms"),
        ('@platform.apple(android: "17.0") record User { id: int64; }', "ANNOTATION_ARGUMENTS", "@platform.apple takes distinct named platforms"),
        ('@platform.apple(ios: "17.0", ios: "18.0") record User { id: int64; }', "ANNOTATION_ARGUMENTS", "@platform.apple takes distinct named platforms"),
        ("@platform.apple(ios: 17) record User { id: int64; }", "ANNOTATION_ARGUMENTS", "expects a version string"),
        (f'@platform.apple(ios: "{"9" * 5000}") record User {{ id: int64; }}', "ANNOTATION_ARGUMENTS", "expects a version string"),
        ('@platform.apple(ios: "latest") record User { id: int64; }', "ANNOTATION_ARGUMENTS", "expects a version string"),
        ('@deprecated("old") specialize Box<int32> as IntBox; record Box<T> { item: T; }', "ANNOTATION_PLACEMENT", "@deprecated is not allowed on a specialization"),
    ],
)
def test_catalog_rejects_unknown_misplaced_repeated_and_malformed_annotations(source, code, message):
    with pytest.raises(SemanticError, match=message) as raised:
        check(source)

    assert raised.value.code == code
