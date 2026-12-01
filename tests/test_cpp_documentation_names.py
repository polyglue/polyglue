import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CPP_FENCES = ("cpp", "c++", "objc", "objectivec", "objective-cpp")
C_NAME = re.compile(r"\b(?:polyglue|POLYGLUE)_\w+")


def cpp_lines_with_c_names(text: str) -> list[str]:
    found = []

    for match in re.finditer(r"```(\S+)\n(.*?)```", text, re.DOTALL):
        if match.group(1) not in CPP_FENCES:
            continue

        found.extend(line.strip() for line in match.group(2).splitlines() if C_NAME.search(line) and 'extern "C"' not in line)

    return found


def test_cpp_snippets_use_cpp_names_and_keep_c_names_on_the_extern_c_line():
    pages = [ROOT / "README.md", *sorted((ROOT / "docs").rglob("*.md"))]
    offending = {page.relative_to(ROOT).as_posix(): lines for page in pages if (lines := cpp_lines_with_c_names(page.read_text(encoding="utf-8")))}

    assert offending == {}


def test_the_scan_flags_a_c_status_inside_cpp_code_but_not_on_an_extern_c_line():
    snippet = '```cpp\nextern "C" polyglue_status exported(void) {\n    return polyglue::StatusCode::code(Setup::install());\n}\npolyglue_status leaked = POLYGLUE_OK;\n```\n```c\npolyglue_status c_code = POLYGLUE_OK;\n```\n'

    assert cpp_lines_with_c_names(snippet) == ["polyglue_status leaked = POLYGLUE_OK;"]
