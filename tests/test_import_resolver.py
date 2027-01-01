import pytest

from polyglue.import_resolver import bind_imports, resolve_symbol
from polyglue.semantic_error import SemanticError
from polyglue.source_parser import parse_source
from polyglue.symbol_table import index_symbols


def make_scope(source):
    unit = parse_source(source, "app.idl", ("app",))
    domain = parse_source("record User {} enum State { Ready = 1 } private record Hidden {}", "domain.idl", ("domain",))
    other = parse_source("record User {}", "other.idl", ("other",))
    sibling = parse_source("private record Local {}", "sibling.idl", ("app",))
    empty = parse_source("", "empty.idl", ("empty",))
    units = [unit, domain, other, sibling, empty]
    return unit.header, index_symbols(units), {item.header.name for item in units}


def test_bind_all_import_forms_and_resolve_names():
    header, symbols, modules = make_scope("import domain.User; import domain.{State}; import domain as model; import other.User as OtherUser; import empty as vacant;")
    reachable = {("domain",), ("other",), ("empty",)}
    bindings = bind_imports(header, symbols, modules, reachable)
    assert [(name, item.identity, item.is_module) for name, item in bindings.items()] == [("User", ("domain", "User"), False), ("State", ("domain", "State"), False), ("model", ("domain",), True), ("OtherUser", ("other", "User"), False), ("vacant", ("empty",), True)]
    assert bindings["model"].span == header.imports[2].span
    for name, expected in [(("User",), ("domain", "User")), (("model", "State"), ("domain", "State")), (("Local",), ("app", "Local")), (("other", "User"), ("other", "User")), (("app", "Local"), ("app", "Local"))]:
        assert resolve_symbol(name, header, bindings, symbols, modules, reachable, header.span) == expected


def test_file_local_imports_and_case_sensitive_symbols():
    header, symbols, modules = make_scope("import domain.User;")
    reachable = {("domain",)}
    assert bind_imports(header, symbols, modules, reachable)["User"].identity == ("domain", "User")
    second = parse_source("", "second.idl", ("app",)).header
    bindings = bind_imports(second, symbols, modules, reachable)
    assert bindings == {}
    for name in [("User",), ("domain", "user")]:
        with pytest.raises(SemanticError) as error:
            resolve_symbol(name, second, bindings, symbols, modules, reachable, second.span)
        assert error.value.code == "UNKNOWN_SYMBOL"
        assert error.value.span.source_name == "second.idl"


@pytest.mark.parametrize(
    ("source", "code"),
    [
        ("import domain.Hidden;", "PRIVATE_SYMBOL"),
        ("import domain.{Hidden};", "PRIVATE_SYMBOL"),
        ("import domain.Missing;", "UNKNOWN_SYMBOL"),
        ("import missing.User;", "UNKNOWN_MODULE"),
        ("import missing.{User};", "UNKNOWN_MODULE"),
        ("import other.User;", "UNDECLARED_DEPENDENCY"),
        ("import other as remote;", "UNDECLARED_DEPENDENCY"),
        ("import domain.User as Local;", "IMPORT_CONFLICT"),
        ("import domain.User; import domain.State as User;", "IMPORT_CONFLICT"),
        ("import domain.{User, User};", "IMPORT_CONFLICT"),
    ],
)
def test_invalid_imports(source, code):
    header, symbols, modules = make_scope(source)
    with pytest.raises(SemanticError) as error:
        bind_imports(header, symbols, modules, {("domain",)})
    assert error.value.code == code
    assert error.value.span == header.imports[-1].span
    if code in ("PRIVATE_SYMBOL", "IMPORT_CONFLICT"):
        assert len(error.value.related) == 1


def test_ambiguous_module_and_symbol_import():
    header, symbols, modules = make_scope("import domain.User as model;")
    modules.add(("domain", "User"))
    with pytest.raises(SemanticError) as error:
        bind_imports(header, symbols, modules, {("domain",), ("domain", "User")})
    assert error.value.code == "AMBIGUOUS_IMPORT"
    assert error.value.related == (symbols[("domain", "User")].span,)


def test_a_module_that_is_not_a_dependency_does_not_change_an_import():
    header, symbols, modules = make_scope("import domain.User as Person;")
    modules.add(("domain", "User"))
    assert bind_imports(header, symbols, modules, {("domain",)})["Person"].identity == ("domain", "User")
    with pytest.raises(SemanticError) as error:
        bind_imports(header, symbols, modules, set())
    assert error.value.code == "UNDECLARED_DEPENDENCY"

    header, symbols, modules = make_scope("import domain as other;")
    bindings = bind_imports(header, symbols, modules, {("domain",)})
    assert resolve_symbol(("other", "User"), header, bindings, symbols, modules, {("domain",)}, header.span) == ("domain", "User")


def test_qualified_module_import_requires_alias():
    header, symbols, modules = make_scope("import domain.nested;")
    modules.add(("domain", "nested"))
    with pytest.raises(SemanticError) as error:
        bind_imports(header, symbols, modules, {("domain", "nested")})
    assert error.value.code == "MODULE_ALIAS_REQUIRED"


def test_alias_reference_checks_visibility_dependencies_and_conflicts():
    header, symbols, modules = make_scope("import domain as other;")
    reachable = {("domain",), ("other",)}
    bindings = bind_imports(header, symbols, modules, reachable)
    for name, code in [(("other",), "MODULE_NOT_SYMBOL"), (("other", "Hidden"), "PRIVATE_SYMBOL"), (("other", "User"), "AMBIGUOUS_REFERENCE"), (("missing", "User"), "UNKNOWN_MODULE")]:
        with pytest.raises(SemanticError) as error:
            resolve_symbol(name, header, bindings, symbols, modules, reachable, header.span)
        assert error.value.code == code
    with pytest.raises(SemanticError) as error:
        resolve_symbol(("other", "User"), header, {}, symbols, modules, {("domain",)}, header.span)
    assert error.value.code == "UNDECLARED_DEPENDENCY"


def test_explicit_symbol_import_disambiguates_module_name():
    header, symbols, modules = make_scope("import domain.User;")
    modules.add(("domain", "User"))
    bindings = bind_imports(header, symbols, modules, {("domain",)})
    assert bindings["User"].identity == ("domain", "User")
    assert not bindings["User"].is_module


def test_module_alias_only_qualifies_direct_members():
    unit = parse_source("import domain as model;", "app.idl", ("app",))
    parent = parse_source("", "domain.idl", ("domain",))
    nested = parse_source("record User {}", "child.idl", ("domain", "child"))
    units = [unit, parent, nested]
    symbols = index_symbols(units)
    modules = {item.header.name for item in units}
    reachable = {parent.header.name, nested.header.name}
    bindings = bind_imports(unit.header, symbols, modules, reachable)
    with pytest.raises(SemanticError) as error:
        resolve_symbol(("model", "child", "User"), unit.header, bindings, symbols, modules, reachable, unit.header.span)
    assert error.value.code == "UNKNOWN_MODULE"
    assert resolve_symbol(("domain", "child", "User"), unit.header, bindings, symbols, modules, reachable, unit.header.span) == ("domain", "child", "User")
