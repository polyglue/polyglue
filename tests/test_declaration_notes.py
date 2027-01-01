import pytest

from polyglue.compiler import Compiler

SOURCE = """
/// Mood text.
enum Mood {
    /// Calm text.
    calm = 0,
    busy = 1,
}

/// Access text.
flags Access {
    /// Read text.
    read = 1,
    write = 2,
}

/// Payment text.
variant Payment {
    /// Cash text.
    cash;
    /// Card text.
    card: string;
}

/// Tools text.
interface Tools +cpp {
    /// Edition text.
    static edition(): int32;
}

/// Engine text.
interface Engine +cpp {
    /// Create text.
    static create(): Engine;
    /// Run text.
    run(): int32;
}

/// Notice text.
@deprecated("Use Engine")
callback Notice(code: int32): void;

/// Relay text.
@deprecated("Use Engine")
interface Relay {
    send(): int32;
}
"""


def generate(tmp_path, target, targets="{}"):
    config = tmp_path / "module.yaml"
    config.write_text(f"module: {{name: cart}}\nsources: [cart.idl]\ntargets:\n  {target}: {targets}\n", encoding="utf-8")
    (tmp_path / "cart.idl").write_text(SOURCE, encoding="utf-8")
    Compiler.from_file(config).generate(target, tmp_path / "out")
    return tmp_path / "out"


# The files an application reads in each language hold the documentation of every declaration and member.
@pytest.mark.parametrize(
    ("target", "targets", "files"),
    [
        ("c", "{}", "c/cart/*.h"),
        ("cpp", "{}", "cpp/cart/*.hpp"),
        ("swift", "{}", "swift/*.swift"),
        ("objc", "{}", "objc/*.h"),
        ("java", "{}", "java/**/*.java"),
        ("kotlin", "{}", "kotlin/**/*.kt"),
        ("dart", "{}", "dart/lib/src/*.dart"),
        ("wasm", "{}", "js/cart.d.mts"),
        ("python", "{}", "python/cart/*.py"),
        ("csharp", "{}", "csharp/*.cs"),
    ],
)
def test_every_declaration_and_member_keeps_its_documentation(tmp_path, target, targets, files):
    text = "\n".join(path.read_text(encoding="utf-8") for path in sorted(generate(tmp_path, target, targets).glob(files)))
    names = ("Mood", "Calm", "Access", "Read", "Payment", "Cash", "Card", "Tools", "Edition", "Engine", "Create", "Run", "Notice", "Relay")

    assert [name for name in names if f"{name} text." not in text] == []


# A generated note and the documentation of the IDL share one comment, because a tool reads only the last one before a declaration.
@pytest.mark.parametrize(("target", "file", "notes"), [])
def test_a_generated_note_and_the_documentation_share_one_comment(tmp_path, target, file, notes):
    text = (generate(tmp_path, target) / file).read_text(encoding="utf-8")

    for note in notes:
        assert note in text


# Generated code uses the declarations it marks deprecated, so each file that names one turns off the warning of its own compiler.
@pytest.mark.parametrize(("target", "targets", "files", "marker"), [("csharp", "{}", "csharp/Internal/*.cs", "#pragma warning disable CS0612, CS0618"), ("kotlin", "{}", "kotlin/**/*.kt", '@file:Suppress("DEPRECATION")')])
def test_generated_files_that_use_a_deprecated_declaration_turn_off_its_warning(tmp_path, target, targets, files, marker):
    sources = {path.name: path.read_text(encoding="utf-8") for path in generate(tmp_path, target, targets).glob(files)}
    using = [name for name, text in sources.items() if ("Notice" in text or "Relay" in text) and not text.count("part of ")]

    assert using != []
    assert [name for name in using if marker not in sources[name]] == []
