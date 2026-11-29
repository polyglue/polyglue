import itertools

import pytest

from polyglue.dependency_graph import dependency_closure
from polyglue.semantic_error import SemanticError
from polyglue.source_parser import parse_source
from polyglue.source_scope import SourceScope
from polyglue.symbol_table import index_symbols

ROOT = ("app",)
LEFT = ("left",)
RIGHT = ("right",)
LEAF = ("shared",)
SPAN = parse_source("module app;", "app.idl").header.span


def test_transitive_diamond_and_isolated_module():
    graph = {ROOT: {LEFT, RIGHT}, LEFT: {LEAF}, RIGHT: {LEAF}, LEAF: set(), ("isolated",): set()}
    assert dependency_closure(graph, ROOT, SPAN) == frozenset({LEFT, RIGHT, LEAF})
    assert dependency_closure(graph, LEAF, SPAN) == frozenset()


@pytest.mark.parametrize(
    ("graph", "code", "message"),
    [
        ({}, "UNKNOWN_MODULE", "Unknown module: app"),
        ({ROOT: {LEFT}}, "UNKNOWN_MODULE", "Missing dependency: app -> left"),
        ({ROOT: {LEFT}, LEFT: {LEAF}}, "UNKNOWN_MODULE", "Missing dependency: app -> left -> shared"),
        ({ROOT: {ROOT}}, "DEPENDENCY_CYCLE", "Module dependency cycle: app -> app"),
        ({ROOT: {LEFT}, LEFT: {RIGHT}, RIGHT: {LEFT}}, "DEPENDENCY_CYCLE", "Module dependency cycle: app -> left -> right -> left"),
        ({ROOT: {LEFT, RIGHT}}, "UNKNOWN_MODULE", "Missing dependency: app -> left"),
    ],
)
def test_invalid_dependency_graph(graph, code, message):
    with pytest.raises(SemanticError) as raised:
        dependency_closure(graph, ROOT, SPAN)
    assert raised.value.code == code
    assert str(raised.value) == message
    assert raised.value.span == SPAN


def test_long_dependency_chain_does_not_recurse():
    modules = [(f"m{index}",) for index in range(2500)]
    graph = {left: {right} for left, right in itertools.pairwise(modules)}
    graph[modules[-1]] = set()
    assert dependency_closure(graph, modules[0], SPAN) == frozenset(modules[1:])


def test_scope_resolves_transitive_dependencies_and_preserves_file_local_imports():
    first = parse_source("module app; import shared.User as Account;", "first.idl")
    second = parse_source("module app;", "second.idl")
    shared = parse_source("module shared; record User {} private record Secret {}", "shared.idl")
    isolated = parse_source("module isolated; record Other {}", "isolated.idl")
    symbols = index_symbols([first, second, shared, isolated])
    graph = {ROOT: {LEFT}, LEFT: {LEAF}, LEAF: set(), ("isolated",): set()}
    scope = SourceScope.from_graph(first.header, symbols, graph)
    other = SourceScope.from_graph(second.header, symbols, graph)
    assert scope.resolve(("Account",), SPAN) == ("shared", "User")
    assert other.resolve(("shared", "User"), SPAN) == ("shared", "User")
    with pytest.raises(SemanticError, match="Unknown declaration"):
        other.resolve(("Account",), SPAN)
    with pytest.raises(SemanticError, match="Private declaration"):
        scope.resolve(("shared", "Secret"), SPAN)
    with pytest.raises(SemanticError, match="not a declared dependency"):
        scope.resolve(("isolated", "Other"), SPAN)
    assert scope.symbols is other.symbols is symbols
    with pytest.raises(TypeError):
        symbols[("app", "User")] = symbols[("shared", "User")]
    with pytest.raises(TypeError):
        scope.bindings["new"] = scope.bindings["Account"]
