"""Compile the code blocks of the user guides against freshly generated bindings, and fail on a block that is neither compiled nor listed with a reason."""

import argparse
import sys
from pathlib import Path

from snippets.languages.c import C
from snippets.languages.cpp import Cpp
from snippets.languages.csharp import CSharp
from snippets.languages.dart import Dart
from snippets.languages.idl import Idl
from snippets.languages.imported_swift import ImportedSwift
from snippets.languages.java import Java
from snippets.languages.javascript import JavaScript
from snippets.languages.kotlin import Kotlin
from snippets.languages.objc import Objc
from snippets.languages.python import Python
from snippets.languages.swift import Swift
from snippets.languages.typescript import TypeScript
from snippets.snippet_checker import SnippetChecker
from snippets.snippet_error import SnippetError


def checker(root: Path) -> SnippetChecker:
    return SnippetChecker(root, [Idl(), C("clang"), Cpp("clang++", root), Swift(), ImportedSwift(), Objc("clang"), Kotlin(root), Java(), Dart(), JavaScript(root), TypeScript(root), Python(), CSharp()])


def main() -> int:
    options = argparse.ArgumentParser(description=__doc__)
    options.add_argument("--root", type=Path, default=Path.cwd())
    options.add_argument("--language", action="append", default=[], help="A language to compile, such as swift. Repeat it for several. Without it, only the inventory is checked")
    options.add_argument("--page", help="Compile only the snippets of one page, such as languages/swift")
    options.add_argument("--work", type=Path, default=Path("build/snippets"), help="The folder of the generated projects, which each run replaces")
    arguments = options.parse_args()
    failed = False

    try:
        snippets = checker(arguments.root.resolve())
        problems = snippets.listed()

        for problem in problems:
            print(problem)

        for name in arguments.language:
            work = arguments.work.resolve()
            failures = snippets.check(name, work, arguments.page)
            failed = failed or bool(failures)

            for block, output in failures.items():
                print(f"{block} does not compile:\n{output.replace(f'{work}/', '')}\n")

            print(f"{name}: {len(snippets.blocks(name, arguments.page)) - len(failures)} snippets compiled, {len(failures)} failed, {len(snippets.blocks(name, arguments.page, excluded=True))} listed as not compiled")
    except SnippetError as error:
        print(error, file=sys.stderr)
        return 1

    return 1 if failed or problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
