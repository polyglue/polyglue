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


# The objc folder of a module holds the public Objective-C headers, and its internal folder holds the Objective-C++ headers of its sources.
def compiler_command(header: Path, bundle: Path) -> tuple[str, ...]:
    if header.relative_to(bundle).parts[0] == "objc":
        return OBJC_COMPILER if header.suffix == ".h" else OBJCPP_COMPILER

    return C_COMPILER if header.suffix == ".h" else CPP_COMPILER


# A module whose YAML is the app has its support folder inside its generated folder, and a project names its own with --support.
def include_folders(bundle: Path, support: Path | None, dependencies: list[Path], includes: list[Path]) -> list[Path]:
    support_folder = support or bundle / "support"
    folders = [*(folder for module in (bundle, *dependencies) for folder in (module, *(module / language for language in ("c", "cpp", "objc")))), *(support_folder / language / "include" for language in ("c", "cpp", "objc")), *includes]
    return [folder for folder in folders if folder.is_dir()]


# Compiles a source that includes nothing but one header, so a header that needs another include fails.
def compile_alone(header: Path, bundle: Path, folders: list[Path]) -> str:
    compiler, language, *options = compiler_command(header, bundle)
    command = [compiler, "-x", language, *options, "-Wall", "-Wextra", "-Werror", "-fsyntax-only", *(f"-I{folder}" for folder in folders), "-"]
    completed = subprocess.run(command, check=False, input=f'#include "{header}"\n', capture_output=True, text=True, timeout=120)
    return "" if completed.returncode == 0 else f"{header}\n{completed.stderr}"


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile every generated C, C++ and Objective-C header of a module on its own.")
    parser.add_argument("bundles", nargs="+", type=Path, help="The generated folder of a module.")
    parser.add_argument("--dependency", action="append", default=[], type=Path, help="The generated folder of a module that the checked modules import.")
    parser.add_argument("--support", type=Path, help="The support folder of the project. Defaults to the support folder inside each generated folder.")
    parser.add_argument("--include", action="append", default=[], type=Path, help="A folder of app headers that the external types of the checked modules name.")
    arguments = parser.parse_args()
    dependencies = [dependency.resolve() for dependency in arguments.dependency]
    support = arguments.support.resolve() if arguments.support else None
    includes = [include.resolve() for include in arguments.include]
    checks = []

    for bundle in arguments.bundles:
        root = bundle.resolve()
        headers = [path for path in sorted(root.rglob("*")) if path.suffix in HEADER_SUFFIXES and path.relative_to(root).parts[0] != "support"]

        if not headers:
            print(f"No generated headers in {bundle}", file=sys.stderr)
            return 1

        folders = include_folders(root, support, dependencies, includes)
        checks.extend((header, root, folders) for header in headers)

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        failures = [message for message in pool.map(lambda check: compile_alone(*check), checks) if message]

    print("\n".join(failures), file=sys.stderr, end="")
    print(f"Compiled {len(checks) - len(failures)} of {len(checks)} headers on their own")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
