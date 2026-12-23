from pathlib import Path

import pytest
from native_headers import read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def project(root: Path, source: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "module.yaml").write_text("module: {name: tree}\nsources: [tree.idl]\ntargets:\n  c: {}\n  cpp: {namespace: tree}\n", encoding="utf-8")
    (root / "tree.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


SOURCE = "record Node { name: string; children: list<Node>; } record Forest { trees: list<Tree>; } record Tree { root: Node; groves: list<Forest>; } interface Store { put(node: Node): int32; forest(): Forest; }"


def test_records_that_list_themselves_are_owned_and_declared_before_their_helpers(tmp_path):
    config = project(tmp_path / "input", SOURCE)
    compiler = Compiler.from_file(config)
    plan = compiler.validate("cpp")
    compiler.generate("c", tmp_path / "c")
    compiler.generate("cpp", tmp_path / "cpp")
    header = read_header(tmp_path / "c" / "tree.h")
    cpp = read_header(tmp_path / "cpp" / "tree.hpp")
    records = {record.type.cpp_name: record.type for record in plan.records}

    assert plan.recursive == frozenset({"tree_node", "tree_forest", "tree_tree"})
    assert all(item.owned_name and item.captures_list for item in records.values())
    assert header.index("typedef struct tree_node tree_node;") < header.index("typedef struct tree_list_node {") < header.index("typedef struct tree_node {")
    assert header.index("static inline polyglue_status polyglue_private_check_tree_list_node(tree_list_node value, uint64_t *total);") < header.index("typedef struct tree_node {")
    assert header.index("typedef struct tree_node {") < header.index("static inline polyglue_status polyglue_private_check_tree_list_node(tree_list_node value, uint64_t *total) {")
    assert cpp.index("struct Node;") < cpp.index("struct Node {") < cpp.index("struct Forest;\nstruct Tree;") < cpp.index("struct Forest {")
    assert "    static tree_node toNative(const ::tree::Node& value, ::polyglue::detail::ListValue& listValues);" in cpp
    assert "inline ::tree::Node Conversion<tree_node>::fromOwned(const tree_node_owned& value) {" in cpp
    assert "inline ::std::vector<::tree::Node> Conversion<tree_list_node>::fromNative(const tree_list_node& value) {\n    ::std::vector<::tree::Node> result;" in cpp


def test_a_record_in_its_own_cycle_through_a_map_value_is_rejected(tmp_path):
    with pytest.raises(SemanticError, match="hold themselves in place, also through an optional or a map: tree.Node -> tree.Node"):
        Compiler.from_file(project(tmp_path / "map", "record Node { kids: map<string, Node>; children: list<Node>; }")).validate("cpp")


def test_a_generic_instance_that_holds_itself_in_place_is_named_once(tmp_path):
    with pytest.raises(SemanticError, match=r": tree\.Link -> tree\.Chain<tree\.Link> -> tree\.Link\. Hold one|: tree\.Chain<tree\.Link> -> tree\.Link -> tree\.Chain<tree\.Link>\. Hold one"):
        Compiler.from_file(project(tmp_path / "generic", "record Chain<T> { value: T; } record Link { next: optional<Chain<Link>>; }")).validate("cpp")


def test_managed_targets_reject_records_that_list_themselves(tmp_path):
    with pytest.raises(SemanticError, match="Records that list themselves currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path / "managed", "record Node { children: list<Node>; }")).validate("kotlin")


def test_a_reference_anywhere_in_the_cycle_makes_every_record_capture_providers(tmp_path):
    source = "interface Listener { heard(): void; } record Branch { listener: Listener; nodes: list<Node>; } record Node { branches: list<Branch>; } interface Store { put(node: Node): int32; }"
    plan = Compiler.from_file(project(tmp_path / "providers", source)).validate("cpp")
    records = {record.type.cpp_name: record.type for record in plan.records}

    assert records["Node"].captures_providers and records["Branch"].captures_providers
