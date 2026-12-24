import argparse
import json
import re
import subprocess
import sys
from pathlib import Path
from threading import Timer
from typing import Self

FIXTURE = Path(__file__).resolve().parent.parent / "conformance" / "signatures"
INVENTORY = FIXTURE / "signatures.json"
TIMEOUT = 300
MODULE_QUALIFIERS = re.compile(r"\b(?:Swift|Atlas)\.")
ROOT_QUALIFIERS = re.compile(r"(?<![\w>])::")
SPACES = re.compile(r"\s+")
OPENING_SPACES = re.compile(r"<\s+")
JAVAP_MEMBER = re.compile(r"^\s+(public .*);$")
JAVAP_DROPPED = ("public boolean equals(java.lang.Object)", "public int hashCode()", "public java.lang.String toString()")
# Clang spells the ownership ARC infers, which no header writes.
ARC_QUALIFIERS = re.compile(r"\s*__(?:strong|autoreleasing)\b")
DART_DROPPED = ("==", "hashCode")
# The element flags of the Dart analysis server protocol.
DART_FINAL = 0x04
DART_STATIC = 0x08
MACRO_VALUE = re.compile(r"^#define (\w+) \(\(\w+\)(-?\d+)LL\)$")
JAVASCRIPT_SURFACE = """
const api = await import(process.argv[1]);
const functions = (target) => Object.getOwnPropertyNames(target).filter((name) => typeof target[name] === "function").sort().map((name) => `${name}/${target[name].length}`);
const surface = { exports: Object.keys(api).sort(), "Survey kind": [typeof api.Survey === "function" ? "class" : typeof api.Survey], "Survey statics": functions(api.Survey), Terrain: Object.entries(api.Terrain).map(([name, value]) => typeof value === "function" ? `${name}/${value.length}` : `${name} = ${value}`).sort(), Place: [`constructor/${api.Place.length}`] };
console.log(JSON.stringify(surface));
"""


# A client of the analysis server of the Dart SDK, which reads declarations with the analyzer that also checks an application.
class DartAnalysisServer:
    def __init__(self, package: Path) -> None:
        self.package = package.resolve()
        self.requests = 0
        self.process = subprocess.Popen(["dart", "language-server", "--protocol=analyzer"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
        self.timer = Timer(TIMEOUT, self.process.kill)

    def __enter__(self) -> Self:
        self.timer.start()
        return self

    def __exit__(self, *details: object) -> None:
        self.timer.cancel()
        self.process.kill()
        self.process.communicate()

    def receive(self) -> dict:
        line = self.process.stdout.readline()

        if not line:
            raise RuntimeError("The Dart analysis server ended before it answered")

        return json.loads(line)

    def request(self, method: str, parameters: dict) -> dict:
        self.requests += 1
        identifier = str(self.requests)
        self.process.stdin.write(json.dumps({"id": identifier, "method": method, "params": parameters}) + "\n")
        self.process.stdin.flush()

        while (message := self.receive()).get("id") != identifier:
            pass

        if "error" in message:
            raise RuntimeError(f"{method} failed: {message['error']['message']}")

        return message.get("result", {})

    # The file that declares each name an application reads through the package entry. A name the entry does not export has no file.
    def declaring_files(self, module: str, names: list[str]) -> dict[str, str]:
        probe = str(self.package / "lib" / "signature_probe.dart")
        content = f"import 'package:{module}/{module}.dart' as api;\n" + "".join(f"typedef Probe{index} = api.{name};\n" for index, name in enumerate(names))
        self.request("analysis.setAnalysisRoots", {"included": [str(self.package)], "excluded": []})
        self.request("analysis.updateContent", {"files": {probe: {"type": "add", "content": content}}})
        navigation = self.request("analysis.getNavigation", {"file": probe, "offset": 0, "length": len(content)})
        files = {}

        for region in navigation["regions"]:
            name = content[region["offset"] : region["offset"] + region["length"]]

            if name in names:
                files[name] = navigation["files"][navigation["targets"][region["targets"][0]]["fileIndex"]]

        return files

    def outlines(self, files: set[str]) -> dict[str, dict]:
        self.request("analysis.setSubscriptions", {"subscriptions": {"OUTLINE": sorted(files)}})
        outlines = {}

        while files - outlines.keys():
            message = self.receive()

            if message.get("event") == "analysis.outline":
                outlines[message["params"]["file"]] = message["params"]["outline"]

        return outlines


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


def objc_type(text: str) -> str:
    return normalize(ARC_QUALIFIERS.sub("", text))


def objc_method(node: dict) -> str:
    inner = node.get("inner", [])
    parameters = [f"({objc_type(parameter['type']['qualType'])}){parameter['name']}" for parameter in inner if parameter["kind"] == "ParmVarDecl"]
    parts = node["name"].split(":")
    selector = " ".join(f"{part}:{parameter}" for part, parameter in zip(parts, parameters, strict=False)) if parameters else parts[0]
    unavailable = " NS_UNAVAILABLE" if any(attribute["kind"] == "UnavailableAttr" for attribute in inner) else ""
    return f"{'-' if node['instance'] else '+'} ({objc_type(node['returnType']['qualType'])}){selector}{unavailable}"


def objc_property(node: dict) -> str:
    attributes = [attribute for attribute in ("nonatomic", "readonly", "copy", "strong", "weak") if node.get(attribute)]
    return f"@property ({', '.join(attributes)}) {objc_type(node['type']['qualType'])} {node['name']}"


def objc_surface(header: Path, includes: list[str], inventory: dict) -> dict[str, list[str]]:
    flags = [f"-I{include}" for include in includes]
    prefix = inventory["objc"]["prefix"]
    tree = json.loads(run(["clang", "-x", "objective-c", "-fobjc-arc", "-fsyntax-only", *flags, "-Xclang", "-ast-dump=json", str(header)]))
    surface = {}

    for node in tree["inner"]:
        name = node.get("name", "")
        kind = node["kind"]

        if not name.startswith(prefix):
            continue

        # A header may declare a class or an enum ahead of its definition, and Clang lists each declaration apart.
        if kind in ("ObjCInterfaceDecl", "ObjCProtocolDecl"):
            surface.setdefault(name, [f"@interface {name} : {node['super']['name']}" if kind == "ObjCInterfaceDecl" else f"@protocol {name}"])

        if kind == "EnumDecl":
            surface.setdefault(name, [f"enum {name} : {node['fixedUnderlyingType']['qualType']}"])

        if kind == "TypedefDecl" and "^" in node["type"]["qualType"]:
            surface[name] = [f"typedef {objc_type(node['type']['qualType'])}"]

        for member in node.get("inner", []):
            if member.get("isImplicit"):
                continue

            if member["kind"] == "ObjCMethodDecl":
                surface[name].append(objc_method(member))

            if member["kind"] == "ObjCPropertyDecl":
                surface[name].append(objc_property(member))

            if member["kind"] == "EnumConstantDecl":
                surface[name].append(f"{member['name']} = {member['inner'][0]['value']}")

    return {group: sorted(members) for group, members in surface.items()}


# The readers of Kotlin, Python and C# print a name at the margin and its members indented below it.
def parse_listing(text: str) -> dict[str, list[str]]:
    surface = {}
    members = []

    for line in text.splitlines():
        if line.startswith(" "):
            members.append(line.strip())
        else:
            members = surface.setdefault(line, [])

    return {group: sorted(members) for group, members in surface.items()}


def kotlin_surface(classpath: str, inventory: dict) -> dict[str, list[str]]:
    package = inventory["kotlin"]["package"]
    listing = parse_listing(run(["java", "-cp", classpath, "polyglue.example.SignatureReader", *(f"{package}.{group}" for group in inventory["kotlin"]["groups"])]))
    return {group.removeprefix(f"{package}."): members for group, members in listing.items()}


def dart_members(outline: dict) -> list[str]:
    elements = [child["element"] for child in outline.get("children", [])]
    fields = {element["name"]: element.get("returnType") for element in elements if element["kind"] == "FIELD"}
    owner = outline["element"]
    members = []

    if owner["kind"] == "FUNCTION_TYPE_ALIAS":
        return [f"typedef {owner['name']} = {owner['aliasedType']}"]

    for element in elements:
        name = element["name"]
        kind = element["kind"]
        modifiers = "static " if element["flags"] & DART_STATIC else ""

        # Names that start with polyglue belong to the generated code, so they are no public API.
        if name.startswith("_") or name.rsplit(".", 1)[-1].startswith("polyglue") or name in DART_DROPPED:
            continue

        if kind == "ENUM_CONSTANT":
            members.append(name)

        if kind == "FIELD":
            members.append(f"{modifiers}{'final ' if element['flags'] & DART_FINAL else ''}{element['returnType']} {name}")

        if kind == "GETTER":
            members.append(f"{modifiers}{element['returnType']} get {name}")

        if kind == "METHOD":
            members.append(f"{modifiers}{element['returnType']} {name}{element.get('typeParameters', '')}{element['parameters']}")

        # An application cannot call the constructor of an enum.
        if kind == "CONSTRUCTOR" and owner["kind"] != "ENUM":
            members.append(name + re.sub(r"\bthis\.(\w+)", lambda match: f"{fields[match.group(1)]} {match.group(1)}", element["parameters"]))

    return sorted(members)


def dart_surface(package: Path, inventory: dict) -> dict[str, list[str]]:
    with DartAnalysisServer(package) as server:
        files = server.declaring_files(inventory["module"], list(inventory["dart"]["groups"]))
        outlines = server.outlines(set(files.values()))

    declared = {(file, child["element"]["name"]): child for file, outline in outlines.items() for child in outline.get("children", [])}
    return {name: dart_members(declared[(file, name)]) for name, file in files.items()}


def python_surface(packages: Path, inventory: dict) -> dict[str, list[str]]:
    return parse_listing(run([sys.executable, "-B", str(FIXTURE / "python" / "signature-reader.py"), str(packages), inventory["module"]]))


def csharp_surface(assembly: Path, inventory: dict) -> dict[str, list[str]]:
    return parse_listing(run(["dotnet", str(assembly), inventory["csharp"]["namespace"]]))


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
    parser.add_argument("target", choices=["c", "cpp", "swift", "jvm", "javascript", "objc", "kotlin", "dart", "python", "csharp"])
    parser.add_argument("artifact", type=Path, help="The C, C++ or Objective-C header, the Swift symbol graph, the JVM class directory, the JavaScript module, the Kotlin class path, the Dart package, the directory of the Python packages or the C# assembly")
    parser.add_argument("--include", action="append", default=[], help="An include directory for the C, C++ and Objective-C headers")
    arguments = parser.parse_args(argv)
    inventory = json.loads(INVENTORY.read_text(encoding="utf-8"))

    readers = {
        "c": lambda: c_surface(arguments.artifact, arguments.include, inventory),
        "cpp": lambda: cpp_surface(arguments.artifact, arguments.include, inventory),
        "swift": lambda: swift_surface(arguments.artifact, inventory),
        "jvm": lambda: jvm_surface(arguments.artifact, inventory),
        "javascript": lambda: javascript_surface(arguments.artifact),
        "objc": lambda: objc_surface(arguments.artifact, arguments.include, inventory),
        "kotlin": lambda: kotlin_surface(str(arguments.artifact), inventory),
        "dart": lambda: dart_surface(arguments.artifact, inventory),
        "python": lambda: python_surface(arguments.artifact, inventory),
        "csharp": lambda: csharp_surface(arguments.artifact, inventory),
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
