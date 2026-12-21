import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

INVENTORY = Path(__file__).resolve().parent.parent / "conformance" / "signatures" / "signatures.json"
TIMEOUT = 300
MODULE_QUALIFIERS = re.compile(r"\b(?:Swift|Atlas)\.")
ROOT_QUALIFIERS = re.compile(r"(?<![\w>])::")
SPACES = re.compile(r"\s+")
OPENING_SPACES = re.compile(r"<\s+")
JAVAP_MEMBER = re.compile(r"^\s+(public .*);$")
JAVAP_DROPPED = ("public boolean equals(java.lang.Object)", "public int hashCode()", "public java.lang.String toString()")
MACRO_VALUE = re.compile(r"^#define (\w+) \(\(\w+\)(-?\d+)LL\)$")
JAVASCRIPT_SURFACE = """
const api = await import(process.argv[1]);
const functions = (target) => Object.getOwnPropertyNames(target).filter((name) => typeof target[name] === "function").sort().map((name) => `${name}/${target[name].length}`);
const surface = { exports: Object.keys(api).sort(), "Survey kind": [typeof api.Survey === "function" ? "class" : typeof api.Survey], "Survey statics": functions(api.Survey), Terrain: Object.entries(api.Terrain).map(([name, value]) => typeof value === "function" ? `${name}/${value.length}` : `${name} = ${value}`).sort(), Place: [`constructor/${api.Place.length}`] };
console.log(JSON.stringify(surface));
"""


def run(arguments: list[str]) -> str:
    completed = subprocess.run(arguments, capture_output=True, text=True, encoding="utf-8", timeout=TIMEOUT, check=False)

    if completed.returncode != 0:
        raise RuntimeError(f"{arguments[0]} failed with exit {completed.returncode}: {completed.stderr.strip()}")

    return completed.stdout


def normalize(text: str) -> str:
    return OPENING_SPACES.sub("<", SPACES.sub(" ", ROOT_QUALIFIERS.sub("", text))).strip()


def decode_stream(text: str) -> list[dict]:
    decoder = json.JSONDecoder()
    documents = []
    position = 0

    while position < len(text):
        if text[position].isspace():
            position += 1
            continue

        document, position = decoder.raw_decode(text, position)
        documents.append(document)

    return documents


def c_surface(header: Path, includes: list[str], inventory: dict) -> dict[str, list[str]]:
    flags = [f"-I{include}" for include in includes]
    groups = inventory["c"]["groups"]
    names = {member.split("(", 1)[0].rsplit(" ", 1)[1] for member in groups["functions"]}
    constant_names = {member.split(" = ", 1)[0] for member in groups["constants"]}
    record_names = {group.removeprefix("record ") for group in groups if group.startswith("record ")}
    tree = json.loads(run(["clang", "-x", "c", "-std=c11", "-fsyntax-only", *flags, "-Xclang", "-ast-dump=json", str(header)]))
    surface = {"functions": [], "constants": []}

    for node in tree.get("inner", []):
        name = node.get("name")

        if node.get("kind") == "FunctionDecl" and name in names:
            result = normalize(node["type"]["qualType"].split(" (", 1)[0])
            parameters = ", ".join(normalize(f"{parameter['type']['qualType']} {parameter.get('name', '')}") for parameter in node.get("inner", []) if parameter.get("kind") == "ParmVarDecl")
            surface["functions"].append(f"{result} {name}({parameters})")

        if node.get("kind") == "RecordDecl" and name in record_names and node.get("completeDefinition"):
            surface[f"record {name}"] = [normalize(f"{field['type']['qualType']} {field['name']}") for field in node.get("inner", []) if field.get("kind") == "FieldDecl"]

    for line in run(["clang", "-x", "c", "-std=c11", "-E", "-dM", *flags, str(header)]).splitlines():
        match = MACRO_VALUE.match(line)

        if match and match.group(1) in constant_names:
            surface["constants"].append(f"{match.group(1)} = {match.group(2)}")

    surface["functions"].sort()
    surface["constants"].sort()
    return surface


def cpp_members(record: dict) -> tuple[list[str], list[str], list[str]]:
    access = "private" if record.get("tagUsed") == "class" else "public"
    methods = []
    fields = []
    cases = []

    for node in record.get("inner", []):
        kind = node.get("kind")

        if kind == "AccessSpecDecl":
            access = node["access"]
            continue

        if access != "public" or node.get("isImplicit"):
            continue

        if kind == "CXXMethodDecl":
            result = normalize(node["type"]["qualType"].split(" (", 1)[0])
            parameters = ", ".join(normalize(f"{parameter['type']['qualType']} {parameter.get('name', '')}") for parameter in node.get("inner", []) if parameter.get("kind") == "ParmVarDecl")
            prefix = "static " if node.get("storageClass") == "static" else ""
            methods.append(f"{prefix}{result} {node['name']}({parameters})")

        if kind == "FieldDecl":
            fields.append(normalize(f"{node['type']['qualType']} {node['name']}"))

        if kind == "EnumConstantDecl":
            cases.append(node["name"])

    return sorted(methods), fields, cases


def cpp_surface(header: Path, includes: list[str], inventory: dict) -> dict[str, list[str]]:
    flags = [f"-I{include}" for include in includes]
    namespace = inventory["cpp"]["namespace"]
    text = run(["clang++", "-x", "c++", "-std=c++20", "-fsyntax-only", *flags, "-Xclang", "-ast-dump=json", "-Xclang", "-ast-dump-filter", "-Xclang", f"{namespace}::", str(header)])
    surface = {}

    for node in decode_stream(text):
        name = node.get("name")
        group = f"{namespace}::{name}"

        if group not in inventory["cpp"]["groups"] or not node.get("completeDefinition") and node.get("kind") != "EnumDecl":
            continue

        methods, fields, cases = cpp_members(node)
        members = cases if node.get("kind") == "EnumDecl" else methods + fields
        surface[group] = [member.replace(f"{namespace}::", "") for member in members]

    return surface


def swift_surface(symbols: Path, inventory: dict) -> dict[str, list[str]]:
    graph = json.loads(symbols.read_text(encoding="utf-8"))
    kinds = set(inventory["swift"]["kinds"])
    surface = {group: [] for group in inventory["swift"]["groups"]}

    for symbol in graph["symbols"]:
        path = symbol["pathComponents"]

        if len(path) != 2 or path[0] not in surface or symbol["kind"]["identifier"] not in kinds:
            continue

        declaration = "".join(fragment["spelling"] for fragment in symbol["declarationFragments"])
        surface[path[0]].append(SPACES.sub(" ", MODULE_QUALIFIERS.sub("", declaration)).strip())

    return {group: sorted(members) for group, members in surface.items()}


def jvm_surface(classpath: Path, inventory: dict) -> dict[str, list[str]]:
    surface = {}

    for name in inventory["jvm"]["groups"]:
        members = []

        for line in run(["javap", "-public", "-cp", str(classpath), name]).splitlines():
            match = JAVAP_MEMBER.match(line)

            if match and match.group(1) not in JAVAP_DROPPED:
                members.append(match.group(1).replace(" abstract ", " "))

        surface[name] = sorted(members)

    return surface


def javascript_surface(module: Path) -> dict[str, list[str]]:
    return json.loads(run(["node", "--input-type=module", "-e", JAVASCRIPT_SURFACE, str(module.resolve())]))


def expected_surface(inventory: dict, target: str) -> tuple[dict[str, list[str]], dict[tuple[str, str], tuple[str, str]], dict[str, list[tuple[str, str]]]]:
    groups = {group: list(members) for group, members in inventory[target]["groups"].items()}
    replaced = {}
    extra = {}

    for deviation in inventory["deviations"]:
        if deviation["target"] != target:
            continue

        if deviation["expected"] is None:
            extra.setdefault(deviation["group"], []).append((deviation["actual"], deviation["card"]))
            continue

        key = (deviation["group"], deviation["expected"])

        if deviation["expected"] not in groups.get(deviation["group"], []) or key in replaced:
            raise ValueError(f"Deviation {key} does not name one expected {target} declaration")

        replaced[key] = (deviation["actual"], deviation["card"])

    return groups, replaced, extra


def compare(inventory: dict, target: str, actual: dict[str, list[str]]) -> tuple[list[str], list[str]]:
    expected, replaced, extra = expected_surface(inventory, target)
    failures = []
    planned = []

    for group, members in expected.items():
        found = actual.get(group)

        if found is None:
            failures.append(f"{group}: missing from the {target} artifact")
            continue

        accepted = []

        for member in members:
            deviation = replaced.get((group, member))

            if deviation is None:
                accepted.append(member)
                continue

            actual_member, card = deviation

            if member in found:
                failures.append(f"{group}: {member} now matches the specification, so remove its deviation for {card}")

            accepted.append(actual_member)
            planned.append(f"{group}: expected {member}, generated {actual_member} ({card})")

        for actual_member, card in extra.get(group, []):
            if actual_member not in found:
                failures.append(f"{group}: {actual_member} is gone, so remove its deviation for {card}")

            accepted.append(actual_member)
            planned.append(f"{group}: generated {actual_member}, which the specification does not have ({card})")

        ordered = accepted if group in inventory[target].get("ordered", []) else sorted(accepted)

        if found != ordered:
            missing = [member for member in ordered if member not in found]
            unexpected = [member for member in found if member not in ordered]
            failures.append(f"{group}: missing {missing}, unexpected {unexpected}" if missing or unexpected else f"{group}: order differs, expected {ordered}, generated {found}")

    for group in sorted(set(actual) - set(expected)):
        failures.append(f"{group}: the {target} artifact has a group the inventory does not list")

    return failures, planned


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Compare the public API of one compiled target with the hand-written signature inventory.")
    parser.add_argument("target", choices=["c", "cpp", "swift", "jvm", "javascript"])
    parser.add_argument("artifact", type=Path, help="The C or C++ header, the Swift symbol graph, the JVM class directory or the JavaScript module")
    parser.add_argument("--include", action="append", default=[], help="An include directory for the C and C++ headers")
    arguments = parser.parse_args(argv)
    inventory = json.loads(INVENTORY.read_text(encoding="utf-8"))

    readers = {
        "c": lambda: c_surface(arguments.artifact, arguments.include, inventory),
        "cpp": lambda: cpp_surface(arguments.artifact, arguments.include, inventory),
        "swift": lambda: swift_surface(arguments.artifact, inventory),
        "jvm": lambda: jvm_surface(arguments.artifact, inventory),
        "javascript": lambda: javascript_surface(arguments.artifact),
    }
    actual = readers[arguments.target]()
    failures, planned = compare(inventory, arguments.target, actual)

    for line in planned:
        print(f"Planned: {line}")

    for line in failures:
        print(f"Mismatch: {line}", file=sys.stderr)

    if failures:
        return 1

    print(f"The {arguments.target} public API matches the signature inventory")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
