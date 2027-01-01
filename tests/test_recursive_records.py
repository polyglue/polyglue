from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def project(root: Path, source: str) -> Path:
    root.mkdir(parents=True, exist_ok=True)
    (root / "module.yaml").write_text("module: {name: tree}\nsources: [tree.idl]\ntargets:\n  c: {}\n  cpp: {namespace: tree}\n", encoding="utf-8")
    (root / "tree.idl").write_text(source, encoding="utf-8")
    return root / "module.yaml"


SOURCE = "record Node { name: string; children: list<Node>; } record Forest { trees: list<Tree>; } record Tree { root: Node; groves: list<Forest>; } interface Store { put(node: Node): int32; forest(): Forest; }"


def test_records_that_list_themselves_are_owned_and_complete_in_an_order(tmp_path):
    compiler = Compiler.from_file(project(tmp_path / "input", SOURCE))
    plan = compiler.validate("cpp")
    compiler.generate("c", tmp_path / "out")
    node = (tmp_path / "out/cpp/tree/Node.hpp").read_text(encoding="utf-8")
    forest = (tmp_path / "out/cpp/tree/Forest.hpp").read_text(encoding="utf-8")
    records = {record.type.cpp_name: record.type for record in plan.records}

    assert records.keys() == {"Node", "Forest", "Tree"}
    assert "struct Node {\n    std::string name;\n    std::vector<Node> children;\n" in node and "#include <tree/Node.hpp>" not in node
    assert forest.index("\nstruct Tree;\n") < forest.index("struct Forest {") < forest.index("#include <tree/Tree.hpp>")
    # The struct of a list never names its element, so C needs no declaration ahead.
    assert "    polyglue_list children; /* list of tree_node */\n} tree_node;" in (tmp_path / "out/c/tree/node.h").read_text(encoding="utf-8")


def test_a_record_in_its_own_cycle_through_a_map_value_is_rejected(tmp_path):
    with pytest.raises(SemanticError, match="hold themselves in place, also through an optional or a map: tree.Node -> tree.Node"):
        Compiler.from_file(project(tmp_path / "map", "record Node { kids: map<string, Node>; children: list<Node>; }")).validate("cpp")


def test_a_generic_instance_that_holds_itself_in_place_is_named_once(tmp_path):
    with pytest.raises(SemanticError, match=r": tree\.Link -> tree\.Chain<tree\.Link> -> tree\.Link\. Hold one|: tree\.Chain<tree\.Link> -> tree\.Link -> tree\.Chain<tree\.Link>\. Hold one"):
        Compiler.from_file(project(tmp_path / "generic", "record Chain<T> { value: T; } record Link { next: optional<Chain<Link>>; }")).validate("cpp")


def test_managed_targets_reject_records_that_list_themselves(tmp_path):
    with pytest.raises(SemanticError, match="Records that list themselves currently require the C or C\\+\\+ target"):
        Compiler.from_file(project(tmp_path / "managed", "record Node { children: list<Node>; }")).validate("kotlin")


def test_a_reference_anywhere_in_the_cycle_makes_every_record_capture_tokens(tmp_path):
    source = "interface Listener { heard(): void; } record Branch { listener: Listener; nodes: list<Node>; } record Node { branches: list<Branch>; } interface Store { put(node: Node): int32; }"
    plan = Compiler.from_file(project(tmp_path / "providers", source)).validate("cpp")
    records = {record.type.cpp_name: record.type for record in plan.records}

    assert records["Node"].captures_tokens and records["Branch"].captures_tokens
