import re
from pathlib import Path

from polyglue.name_words import NAME_WORDS

ROOT = Path(__file__).resolve().parents[1]
HEADERS = ROOT / "support" / "c" / "include" / "polyglue"
CPP_SUFFIXES = (".cpp", ".hpp", ".mm", ".cpp.jinja", ".hpp.jinja", ".mm.jinja")
C_TYPE = re.compile(r"^\} (polyglue_\w+);|^typedef [^(;]*\(POLYGLUE_CALL\* ?(polyglue_\w+)\)|^typedef [a-z0-9_ ]+ (polyglue_\w+);", re.MULTILINE)
OPAQUE_TYPE = re.compile(r"^typedef struct (polyglue_\w+) \1;", re.MULTILINE)
C_CONSTANT = re.compile(r"^#define (POLYGLUE_[A-Z0-9_]+) [^\n]+|^    (POLYGLUE_[A-Z0-9_]+) = ", re.MULTILINE)
CPP_NAME = re.compile(r"^(?:using (\w+) = (polyglue_\w+)|inline constexpr auto (\w+) = (POLYGLUE_\w+));$", re.MULTILINE)
C_NAME = re.compile(r"\b(polyglue_\w+|POLYGLUE_[A-Z0-9_]+)\b")
STATUS = re.compile(r"^#define (POLYGLUE_\w+) polyglue::Status::", re.MULTILINE)


def header_c_names(text: str) -> set[str]:
    types = {name for match in C_TYPE.finditer(text) for name in match.groups() if name}
    constants = {name for match in C_CONSTANT.finditer(text) for name in match.groups() if name} - set(STATUS.findall(text))
    return {name for name in types | constants if not name.endswith("_H") and name not in {"POLYGLUE_API", "POLYGLUE_WIRE_API", "POLYGLUE_CALL", "POLYGLUE_TOKEN_INIT", "POLYGLUE_WORD_ALIGN", "POLYGLUE_BOOTSTRAP_FUNCTIONS"}}


def cpp_names(text: str) -> dict[str, str]:
    block = text.partition("namespace polyglue::abi {")[2].partition("}  // namespace polyglue::abi")[0]
    return {match.group(2) or match.group(4): f"::polyglue::abi::{match.group(1) or match.group(3)}" for match in CPP_NAME.finditer(block)}


# A type of the C ABI is named in PascalCase in C++, and a constant in camelCase.
def cpp_name(name: str) -> str:
    return f"::polyglue::abi::{NAME_WORDS.resolve(name.split('_', 1)[1].lower(), 'camelCase' if name.isupper() else 'PascalCase')}"


def forbidden_names() -> set[str]:
    names = {"polyglue_status", "POLYGLUE_TOKEN_INIT"}

    for header in HEADERS.glob("*.h"):
        text = header.read_text(encoding="utf-8")
        names |= header_c_names(text) | set(STATUS.findall(text))

    return names


# The C++ files that implement the C API of a module name the types of that API.
def implements_c(path: Path) -> bool:
    return path.is_relative_to(ROOT / "support/cpp/include/polyglue/c") or path.is_relative_to(ROOT / "src/polyglue/templates/c-bridge")


def cpp_sources() -> list[Path]:
    sources = [path for folder in ("support", "examples", "tests/native") for path in (ROOT / folder).rglob("*") if path.name.endswith(CPP_SUFFIXES) and not {"node_modules", "generated"} & set(path.parts)]
    templates = [path for path in (ROOT / "src" / "polyglue" / "templates").rglob("*.jinja") if path.name.endswith(CPP_SUFFIXES)]
    return sorted(path for path in sources + templates if not implements_c(path))


# A C name stays only where C++ meets C: an extern "C" line, a preprocessor line, a quoted Jinja value and the definition of an opaque C type.
def c_names_in_cpp(text: str, forbidden: set[str]) -> list[str]:
    found = []

    for line in text.splitlines():
        if 'extern "C"' in line or line.lstrip().startswith("#") or re.match(r"^struct polyglue_\w+ \{", line):
            continue

        unquoted = re.sub(r'"[^"]*"', '""', line)
        found.extend(name for name in C_NAME.findall(unquoted) if name in forbidden)

    return found


def test_each_c_header_gives_every_type_and_constant_a_cpp_name():
    texts = {header.name: header.read_text(encoding="utf-8") for header in sorted(HEADERS.glob("*.h"))}
    # An opaque type can have its C++ name in the header that completes it.
    opaque = {name for text in texts.values() for name in OPAQUE_TYPE.findall(text)}

    for header, text in texts.items():
        names = cpp_names(text)

        assert set(names) - opaque == header_c_names(text) - opaque, header
        assert {name: cpp_name(name) for name in names} == names, header


def test_cpp_sources_and_templates_use_cpp_names_for_c_abi_types_and_constants():
    forbidden = forbidden_names()
    offending = {path.relative_to(ROOT).as_posix(): names for path in cpp_sources() if (names := c_names_in_cpp(path.read_text(encoding="utf-8"), forbidden))}

    assert offending == {}
