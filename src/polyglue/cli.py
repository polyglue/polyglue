import argparse
import json
import sys
from dataclasses import asdict
from importlib.metadata import version
from pathlib import Path

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config
from polyglue.source_span import SourceSpan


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
        command.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a module or project manifest")
        command.add_argument("--target", help="Target to process. Defaults to every target declared in the module YAML")
        command.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")

    generate.add_argument("--output", type=Path, help="Output directory. Defaults to targets.<target>.output or generated/<target> beside the module YAML")
    generate.add_argument("--overwrite-owned", action="store_true")
    options = parser.parse_args(argv)

    try:
        if options.command == "analyze-sources":
            result = analyze_source_config(options.config)
            counts = {"source_files": len(result.units), "declarations": len(result.symbols)}
            message = f"Analyzed {len(result.units)} source files and {len(result.symbols)} declarations."
        else:
            compiler = Compiler.from_file(options.config)
            jobs = generation_jobs(compiler, options)

            # Every selected plan is validated before any output is written.
            for module, targets in jobs:
                for target in targets:
                    compiler.validate(target, module)

            if options.command == "validate":
                counts = {"modules": [{"module": ".".join(module), "targets": list(targets)} for module, targets in jobs]}
                message = "\n".join(f"Validated {', '.join(targets)} bindings for {'.'.join(module)}." for module, targets in jobs)
            else:
                results = []

                for module, targets in jobs:
                    for target in targets:
                        output = options.output or compiler.prepare_output(target, module)
                        files = compiler.generate(target, output, module=module, overwrite_owned=options.overwrite_owned)
                        results.append({"module": ".".join(module), "target": target, "output": str(output), "files": list(files)})

                counts = {"outputs": results}
                message = "\n".join(f"Generated {len(result['files'])} {result['target']} files for {result['module']} in {result['output']}." for result in results)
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


def generation_jobs(compiler: Compiler, options: argparse.Namespace) -> tuple[tuple[tuple[str, ...], tuple[str, ...]], ...]:
    span = SourceSpan(options.config.as_posix(), 1, 1, 1, 1, 0, 0)
    modules = compiler.modules()
    jobs = []

    for module in modules:
        targets = (options.target,) if options.target is not None else compiler.declared_targets(module)

        if not targets:
            raise SemanticError("TARGET_REQUIRED", f"Choose --target or declare targets in the module YAML of {'.'.join(module)}", span)

        jobs.append((module, targets))

    if options.command == "generate" and options.output is not None:
        if len(modules) > 1:
            raise SemanticError("MODULE_REQUIRED", "Use a module YAML when --output is used, because the configuration selects several modules", span)

        if len(jobs[0][1]) > 1:
            raise SemanticError("TARGET_REQUIRED", "Choose --target when --output is used with several declared targets", span)

    return tuple(jobs)
