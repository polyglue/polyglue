import importlib.util
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SPEC = importlib.util.spec_from_file_location("check_snippets", TOOLS / "check-snippets.py")
assert SPEC is not None and SPEC.loader is not None
snippets = importlib.util.module_from_spec(SPEC)
sys.path.insert(0, str(TOOLS))

try:
    SPEC.loader.exec_module(snippets)
finally:
    sys.path.remove(str(TOOLS))

IDL = "interface Cart +cpp {\n    static create(): Cart;\n    add(name: string): int32;\n}"
CONTEXT = "module: shop\ncode:\n  cpp:\n    variables: {cart: std::shared_ptr<shop::Cart>}\n"


def block(language: str, title: str, text: str) -> str:
    return f"📄 **Any · {title}**\n\n```{language}\n{text}\n```\n\n"


def project(root: Path, page: str, context: str = CONTEXT) -> Path:
    for path, text in ((root / "docs/guide.md", page), (root / "conformance/snippets/guide.yaml", context)):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    return root


def run(root: Path, monkeypatch, *arguments: str) -> int:
    monkeypatch.setattr(sys, "argv", ["check-snippets.py", "--root", str(root), "--work", str(root / "work"), *arguments])
    return snippets.main()


def test_every_block_of_the_guides_is_compiled_or_listed_with_a_reason():
    assert snippets.checker(ROOT).listed() == []


def test_a_correct_snippet_passes_and_a_broken_one_fails(tmp_path, monkeypatch, capsys):
    page = "# Guide\n\n" + block("idl", "Describe a Cart", IDL)
    root = project(tmp_path, page + block("cpp", "Add an Apple", 'const auto count = cart->add("apple");'))

    assert run(root, monkeypatch, "--language", "idl", "--language", "cpp") == 0
    assert capsys.readouterr().out == "idl: 1 snippets compiled, 0 failed, 0 listed as not compiled\ncpp: 1 snippets compiled, 0 failed, 0 listed as not compiled\n"

    project(root, page + block("cpp", "Add an Apple", 'const auto count = cart->remove("apple");'))

    assert run(root, monkeypatch, "--language", "cpp") == 1

    output = capsys.readouterr().out
    assert "docs/guide.md:14: cpp snippet 'Add an Apple' does not compile:" in output
    assert "no member named 'remove' in 'shop::Cart'" in output
    assert output.endswith("cpp: 0 snippets compiled, 1 failed, 0 listed as not compiled\n")


def test_a_broken_idl_block_fails(tmp_path, monkeypatch, capsys):
    root = project(tmp_path, "# Guide\n\n" + block("idl", "Describe a Cart", IDL.replace("int32", "Missing")))

    assert run(root, monkeypatch, "--language", "idl") == 1
    assert "UNKNOWN_SYMBOL" in capsys.readouterr().out


def test_an_excluded_snippet_needs_a_reason_and_must_exist(tmp_path, monkeypatch, capsys):
    page = "# Guide\n\n" + block("idl", "Describe a Cart", IDL) + block("cpp", "Read the Header", "class Cart {")
    root = project(tmp_path, page, CONTEXT + "excluded:\n  cpp:\n    Read the Header: The block is an excerpt of a generated header.\n")

    assert run(root, monkeypatch, "--language", "cpp") == 0
    assert capsys.readouterr().out == "cpp: 0 snippets compiled, 0 failed, 1 listed as not compiled\n"

    project(root, page, CONTEXT + 'excluded:\n  cpp:\n    Read the Header: " "\n')

    with pytest.raises(snippets.SnippetError, match="Every excluded cpp snippet needs a reason"):
        snippets.checker(root)

    project(root, page, CONTEXT + "excluded:\n  cpp:\n    Read the Old Header: The block is an excerpt.\n")

    assert run(root, monkeypatch) == 1
    assert capsys.readouterr().out == "docs/guide.md: The context names the cpp snippet 'Read the Old Header', which does not exist\n"

    project(root, page, CONTEXT + "excluded:\n  cpp:\n    Read the Header: The block is an excerpt.\n")
    (root / "docs/guide.md").rename(root / "docs/moved.md")

    assert run(root, monkeypatch) == 1
    assert "conformance/snippets/guide.yaml: The context belongs to no page of the guides\n" in capsys.readouterr().out


def test_a_block_outside_every_check_fails(tmp_path, monkeypatch, capsys):
    assert run(project(tmp_path, "# Guide\n\n" + block("rust", "Create a Cart", "let cart = 1;")), monkeypatch) == 1
    assert capsys.readouterr().out == "docs/guide.md:5: rust snippet 'Create a Cart' has a language that the snippet check does not know\n"

    assert run(project(tmp_path, "# Guide\n\n```cpp\nint count = 1;\n```\n"), monkeypatch) == 1
    assert capsys.readouterr().err == "docs/guide.md:3: The code block has no label line such as **Swift · Create a Cart** above it\n"


def test_a_context_rejects_unknown_keys_and_headings(tmp_path, monkeypatch, capsys):
    page = "# Guide\n\n" + block("idl", "Describe a Cart", IDL)

    assert run(project(tmp_path, page, "modul: shop\n"), monkeypatch) == 1
    assert "The key modul is unknown or holds the wrong type" in capsys.readouterr().err

    assert run(project(tmp_path, page, CONTEXT + "sections:\n  Gone: {module: shop}\n"), monkeypatch, "--language", "idl") == 1
    assert capsys.readouterr().err == "docs/guide.md: The context names headings that do not exist: Gone\n"


def test_a_section_completes_the_interface_it_shows(tmp_path, monkeypatch, capsys):
    page = "# Guide\n\n" + block("idl", "Describe a Cart", IDL) + "## Totals\n\n" + block("idl", "Describe a Total", "interface Cart +cpp {\n    total(): int64;\n}") + block("cpp", "Read the Total", "const auto total = shop::Cart::create()->total();")

    assert run(project(tmp_path, page), monkeypatch, "--language", "cpp") == 1
    assert "no member named 'create' in 'shop::Cart'" in capsys.readouterr().out

    context = CONTEXT + 'sections:\n  Totals: {idl: "interface Cart +cpp { static create(): Cart; }"}\n'

    assert run(project(tmp_path, page, context), monkeypatch, "--language", "cpp") == 0


def test_a_snippet_uses_the_code_above_it_and_a_method_implements_the_interface_of_its_page(tmp_path, monkeypatch, capsys):
    above = block("cpp", "Count the Apples", 'const auto apples = cart->add("apple");')
    method = "int32_t add(std::string name) override {\n    return static_cast<int32_t>(name.size());\n}"
    page = "# Guide\n\n" + block("idl", "Describe a Cart", IDL) + above + block("cpp", "Double the Apples", "const auto pairs = apples * 2;") + block("cpp", "Implement the Cart", method)

    assert run(project(tmp_path, page), monkeypatch, "--language", "cpp") == 0
    capsys.readouterr()

    assert run(project(tmp_path, page.replace("std::string name", "int32_t name").replace("name.size()", "name")), monkeypatch, "--language", "cpp") == 1
    assert "does not compile" in capsys.readouterr().out

    assert run(project(tmp_path, page.replace("int32_t add(std", "int32_t remove(std")), monkeypatch, "--language", "cpp") == 1
    assert "'Implement the Cart' implements remove, which no interface of its page declares" in capsys.readouterr().err
