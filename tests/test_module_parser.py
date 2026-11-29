from polyglue.module_parser import parse_module_header
from polyglue.parser import parse_idl


def test_header_preserves_logical_imports_and_spans():
    source = """/// Domain models.
@deprecated("Use another module")
module app.models;
import common.User;
import common.Page as UserPage;
import common as shared;
import app.domain.{User, State};
"""
    header = parse_module_header(parse_idl(source), "models.idl")
    assert header.name == ("app", "models")
    assert header.span.source_name == "models.idl"
    assert header.span.line == 1
    assert header.span.end_line == 3
    assert header.span.end_column == 19
    assert [(item.path, item.alias, item.members) for item in header.imports] == [(("common", "User"), None, ()), (("common", "Page"), "UserPage", ()), (("common",), "shared", ()), (("app", "domain"), None, ("User", "State"))]
    for item, expected in zip(header.imports, source.splitlines()[3:], strict=True):
        assert item.span.source_name == "models.idl"
        assert source[item.span.start_offset : item.span.end_offset] == expected
        assert item.span.column == 1


def test_no_imports():
    header = parse_module_header(parse_idl("module app;"), "app.idl")
    assert header.name == ("app",)
    assert header.imports == ()


def test_long_import_path_is_flat():
    names = ("app",) + ("nested",) * 3000 + ("User",)
    source = "module example; import " + ".".join(names) + ";"
    tree = parse_idl(source)
    declaration = next(tree.find_data("import_decl"))
    assert len(declaration.children) == len(names)
    assert parse_module_header(tree, "example.idl").imports[0].path == names
