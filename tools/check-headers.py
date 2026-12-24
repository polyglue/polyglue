import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

C_COMPILER = (os.environ.get("CC", "cc"), "c", "-std=c11")
CPP_COMPILER = (os.environ.get("CXX", "c++"), "c++", "-std=c++20")
OBJC_COMPILER = (os.environ.get("CC", "cc"), "objective-c", "-std=c11", "-fobjc-arc")
OBJCPP_COMPILER = (os.environ.get("CXX", "c++"), "objective-c++", "-std=c++20", "-fobjc-arc")
HEADER_SUFFIXES = {".h", ".hpp"}


# The objc folder of a bundle holds the public Objective-C headers and the private Objective-C++ headers of its sources, whose names say private before any suffix the module configures.
def compiler_command(header: Path, bundle: Path) -> tuple[str, ...]:
    if header.relative_to(bundle).parts[0] == "objc":
        return OBJCPP_COMPILER if "private" in header.stem.lower() else OBJC_COMPILER

    return C_COMPILER if header.suffix == ".h" else CPP_COMPILER


def include_folders(bundle: Path, dependencies: list[Path], includes: list[Path]) -> list[Path]:
    folders = [bundle, bundle / "include", bundle / "support/c/include", bundle / "support/cpp/include", bundle / "objc", bundle / "support/objc/include", *(dependency / folder for dependency in dependencies for folder in ("include", "objc")), *includes]
    return [folder for folder in folders if folder.is_dir()]


# Compiles a source that includes nothing but one header, so a header that needs another include fails.
def compile_alone(header: Path, bundle: Path, folders: list[Path]) -> str:
    compiler, language, *options = compiler_command(header, bundle)
    command = [compiler, "-x", language, *options, "-Wall", "-Wextra", "-Werror", "-fsyntax-only", *(f"-I{folder}" for folder in folders), "-"]
    completed = subprocess.run(command, check=False, input=f'#include "{header}"\n', capture_output=True, text=True, timeout=120)
    return "" if completed.returncode == 0 else f"{header}\n{completed.stderr}"


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile every generated C, C++ and Objective-C header of a bundle on its own.")
    parser.add_argument("bundles", nargs="+", type=Path)
    parser.add_argument("--dependency", action="append", default=[], type=Path, help="A bundle of a module that the checked bundles import.")
    parser.add_argument("--include", action="append", default=[], type=Path, help="A folder of app headers that the external types of the checked bundles name.")
    arguments = parser.parse_args()
    dependencies = [dependency.resolve() for dependency in arguments.dependency]
    includes = [include.resolve() for include in arguments.include]
    checks = []

    for bundle in arguments.bundles:
        root = bundle.resolve()
        headers = [path for path in sorted(root.rglob("*")) if path.suffix in HEADER_SUFFIXES and path.relative_to(root).parts[0] != "support"]

        if not headers:
            print(f"No generated headers in {bundle}", file=sys.stderr)
            return 1

        folders = include_folders(root, dependencies, includes)
        checks.extend((header, root, folders) for header in headers)

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        failures = [message for message in pool.map(lambda check: compile_alone(*check), checks) if message]

    print("\n".join(failures), file=sys.stderr, end="")
    print(f"Compiled {len(checks) - len(failures)} of {len(checks)} headers on their own")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
