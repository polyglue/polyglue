import argparse
import json
import sys
from dataclasses import asdict
from importlib.metadata import version
from pathlib import Path

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="polyglue", description="PolyGlue interface compiler")
    parser.add_argument("--version", action="version", version=f"%(prog)s {version('polyglue')}")
    commands = parser.add_subparsers(dest="command", required=True)
    analyze = commands.add_parser("analyze-sources", help="Run source-only IDL analysis over a module or project manifest")
    analyze.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a source project or module manifest")
    analyze.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")
    validate = commands.add_parser("validate", help="Validate a binding plan without writing files")
    generate = commands.add_parser("generate", help="Generate native binding sources")

    for command in (validate, generate):
        command.add_argument("--config", type=Path, default=Path("polyglue.yaml"))
        command.add_argument("--target", required=True)
        command.add_argument("--json", action="store_true")

    generate.add_argument("--output", type=Path, required=True)
    generate.add_argument("--overwrite-owned", action="store_true")
    options = parser.parse_args(argv)

    try:
        if options.command == "analyze-sources":
            result = analyze_source_config(options.config)
            counts = {"source_files": len(result.units), "declarations": len(result.symbols)}
            message = f"Analyzed {len(result.units)} source files and {len(result.symbols)} declarations."
        else:
            compiler = Compiler.from_file(options.config)

            if options.command == "validate":
                plan = compiler.validate(options.target)
                module = ".".join(plan.module)
                counts = {"module": module, "target": options.target}
                message = f"Validated {options.target} bindings for {module}."
            else:
                files = compiler.generate(options.target, options.output, overwrite_owned=options.overwrite_owned)
                counts = {"target": options.target, "files": files}
                message = f"Generated {len(files)} files in {options.output}."
    except SemanticError as error:
        if options.json:
            diagnostic = {"code": error.code, "message": str(error), "span": asdict(error.span), "related": [asdict(span) for span in error.related]}
            print(json.dumps(diagnostic), file=sys.stderr)
        else:
            span = error.span
            print(f"{span.source_name}:{span.line}:{span.column}: {error.code}: {error}", file=sys.stderr)

            for related in error.related:
                print(f"{related.source_name}:{related.line}:{related.column}: related location", file=sys.stderr)

        return 1

    if options.json:
        print(json.dumps(counts))
    else:
        print(message)

    return 0
