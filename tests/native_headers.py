from pathlib import Path


# The whole C or C++ API of a module: the text of every header in its folder, in the order of their names.
def read_api(output: Path, module: str, language: str = "c") -> str:
    folder = output / language / module.replace(".", "/").replace("_", "-")
    headers = sorted(folder.glob("*.h" if language == "c" else "*.hpp"))
    assert headers, f"No {language} headers in {folder}"
    return "\n".join(header.read_text(encoding="utf-8") for header in headers)
