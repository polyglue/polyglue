import re
from pathlib import Path

from polyglue.native_names import cpp_abi_name

ROOT = Path(__file__).resolve().parents[1]
HEADERS = ROOT / "support" / "c" / "include" / "polyglue"
CPP_SUFFIXES = (".cpp", ".hpp", ".mm", ".cpp.jinja", ".hpp.jinja", ".mm.jinja")
OBJC_PRIVATE_TEMPLATES = ("interfaces-private.h.jinja", "records-private.h.jinja", "provider-entry.jinja", "invoke.jinja", "interface-method.jinja", "record-method.jinja", "nominal-cast.jinja", "value-conversions.jinja")
C_TYPE = re.compile(r"^\} (polyglue_\w+);|^typedef [^(;]*\(POLYGLUE_CALL\* ?(polyglue_\w+)\)|^typedef [a-z0-9_ ]+ (polyglue_\w+);", re.MULTILINE)
C_CONSTANT = re.compile(r"^#define (POLYGLUE_[A-Z0-9_]+) [^\n]+|^    (POLYGLUE_[A-Z0-9_]+) = ", re.MULTILINE)
CPP_NAME = re.compile(r"^(?:using (\w+) = (polyglue_\w+)|inline constexpr auto (\w+) = (POLYGLUE_\w+));$", re.MULTILINE)
C_NAME = re.compile(r"\b(polyglue_\w+|POLYGLUE_[A-Z0-9_]+)\b")
STATUS = re.compile(r"^#define (POLYGLUE_\w+) polyglue::Status::", re.MULTILINE)


def header_c_names(text: str) -> set[str]:
    types = {name for match in C_TYPE.finditer(text) for name in match.groups() if name}
    constants = {name for match in C_CONSTANT.finditer(text) for name in match.groups() if name} - set(STATUS.findall(text))
    return {name for name in types | constants if name != "polyglue_status" and not name.endswith("_H") and name not in {"POLYGLUE_API", "POLYGLUE_CALL", "POLYGLUE_TOKEN_INIT", "POLYGLUE_BOOTSTRAP_FUNCTIONS"}}


def cpp_names(text: str) -> dict[str, str]:
    block = text.partition("namespace polyglue::abi {")[2].partition("}  // namespace polyglue::abi")[0]
    return {match.group(2) or match.group(4): f"::polyglue::abi::{match.group(1) or match.group(3)}" for match in CPP_NAME.finditer(block)}


def forbidden_names() -> set[str]:
    names = {"polyglue_status", "POLYGLUE_TOKEN_INIT"}

    for header in HEADERS.glob("*.h"):
        text = header.read_text(encoding="utf-8")
        names |= header_c_names(text) | set(STATUS.findall(text))

    return names


def cpp_sources() -> list[Path]:
    sources = [path for folder in ("support", "examples", "tests/native") for path in (ROOT / folder).rglob("*") if (path.name.endswith(CPP_SUFFIXES) or path.name.endswith("-private.h")) and "node_modules" not in path.parts]
    templates = [path for path in (ROOT / "src" / "polyglue" / "templates").rglob("*.jinja") if path.name.endswith(CPP_SUFFIXES) or (path.parent.name == "objc" and path.name in OBJC_PRIVATE_TEMPLATES)]
    return sorted(sources + templates)


# A C name stays only where C++ meets C: an extern "C" line, a preprocessor line, a quoted Jinja value and the definition of an opaque C type.
def c_names_in_cpp(text: str, forbidden: set[str]) -> list[str]:
    found = []

    for line in text.splitlines():
        if 'extern "C"' in line or line.lstrip().startswith("#") or re.match(r"^struct polyglue_\w+ \{", line):
            continue

        unquoted = re.sub(r'"[^"]*"', '""', line)
        found.extend(name for name in C_NAME.findall(unquoted) if name in forbidden)

    return found


def test_each_c_header_gives_every_type_and_constant_the_cpp_name_the_generator_uses():
    for header in sorted(HEADERS.glob("*.h")):
        text = header.read_text(encoding="utf-8")
        names = cpp_names(text)

        assert set(names) == header_c_names(text), header.name
        assert {name: cpp_abi_name(name) for name in names} == names, header.name

    assert cpp_abi_name("shop_cart_list") == "shop_cart_list"


def test_cpp_sources_and_templates_use_cpp_names_for_c_abi_types_and_constants():
    forbidden = forbidden_names()
    offending = {path.relative_to(ROOT).as_posix(): names for path in cpp_sources() if (names := c_names_in_cpp(path.read_text(encoding="utf-8"), forbidden))}

    assert offending == {}


def test_the_scan_keeps_c_names_only_at_the_boundary():
    text = 'extern "C" polyglue_status exported(polyglue_token token) {\n#include <polyglue/abi.h>\nstruct polyglue_error_details {\n{% if type.value_kind == "POLYGLUE_VALUE_UTF8" %}\n    polyglue_token leaked = POLYGLUE_TOKEN_INIT;\n    return polyglue_provider_release(leaked);\n'

    assert c_names_in_cpp(text, forbidden_names()) == ["polyglue_token", "POLYGLUE_TOKEN_INIT"]
