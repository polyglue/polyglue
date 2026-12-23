import ast
import json
from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.file_header import FileHeader
from polyglue.semantic_error import SemanticError

SOURCE = """/// Pages /users/* of C:\\users\\
/// Ends ??/
/// First\u2028second
@deprecated("Old.\\nint injected = 1; $x \\u2028 \\u0001 \\"q\\" \\\\")
record User { id: int64; }
"""


def generate(root: Path, target: str) -> str:
    config = root / "module.yaml"
    config.write_text(f"module: {{name: shop}}\nsources: [a.idl]\ntargets: {{{target}: {{}}}}\n", encoding="utf-8")
    (root / "a.idl").write_text(SOURCE, encoding="utf-8")
    output = root / target
    Compiler.from_file(config).generate(target, output)
    return "\n".join(path.read_text(encoding="utf-8") for path in sorted(output.rglob("*")) if path.is_file() and path.suffix != ".json" and "support" not in path.relative_to(output).parts[0])


@pytest.mark.parametrize(
    ("target", "documentation"),
    [
        ("c", '/// Pages /users/* of C:\\users&#92;\n/// Ends ??&#47;\n/// First\n/// second\n/// @deprecated Old.\n/// int injected = 1; $x\n///    "q" &#92;\n'),
        ("cpp", '/// Pages /users/* of C:\\users&#92;\n/// Ends ??&#47;\n/// First\n/// second\nstruct [[deprecated("Old.\\nint injected = 1; $x \\u2028 \\u0001 \\"q\\" \\\\")]] User {'),
        ("swift", '/// second\n@available(*, deprecated, message: "Old.\\nint injected = 1; $x \\u{2028} \\u{1} \\"q\\" \\\\")\n'),
        ("java", " * Pages /users/* of C:&#92;users\\\n * Ends ??/\n * First\n * second\n * @deprecated Old.\n"),
        ("kotlin", ' * Pages /users/&#42; of C:\\users\\\n * Ends ??/\n * First\n * second\n */\n@Deprecated("Old.\\nint injected = 1; \\$x \\u2028 \\u0001 \\"q\\" \\\\")\n'),
        ("wasm", " * Pages /users/* of C:\\users\\\n * Ends ??/\n * First\n * second\n * @deprecated Old.\n"),
        ("dart", "/// second\n@Deprecated('Old.\\nint injected = 1; \\$x \\u2028 \\u0001 \"q\" \\\\')\n"),
        ("csharp", '/// second\n/// </summary>\n[global::System.Obsolete("Old.\\nint injected = 1; $x \\u2028 \\u0001 \\"q\\" \\\\")]\n'),
    ],
)
def test_documentation_and_deprecation_text_cannot_leave_its_comment_or_literal(tmp_path, target, documentation):
    assert documentation in generate(tmp_path, target)


def test_python_reads_the_exact_deprecation_message(tmp_path):
    generate(tmp_path, "python")
    tree = ast.parse((tmp_path / "python/python/shop/bindings.py").read_text(encoding="utf-8"))
    user = next(node for node in tree.body if isinstance(node, ast.ClassDef) and node.name == "User")

    assert ast.literal_eval(user.decorator_list[0].args[0]) == json.loads('"Old.\\nint injected = 1; $x \\u2028 \\u0001 \\"q\\" \\\\"')


def test_a_header_line_cannot_leave_its_comment():
    header = FileHeader(copyright="C:\\users\\")
    lines = header.lines("shop", "1", ())

    assert header.apply("shop.h", b"int x;\n", lines).endswith(b"// C:\\users&#92;\n\nint x;\n")
    assert header.apply("Shop.java", b"", lines).endswith(b"// C:&#92;users\\\n\n")
    assert header.apply("shop.py", b"", lines).endswith(b"# C:\\users\\\n\n")


def test_a_header_setting_is_one_line_in_every_language(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text('file_header: {copyright: "First\\u2028second"}\n', encoding="utf-8")

    with pytest.raises(SemanticError, match="must be one nonempty line of text"):
        Compiler.from_file(config).modules()
