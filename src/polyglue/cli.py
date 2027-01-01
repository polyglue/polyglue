import argparse
import json
import sys
from dataclasses import asdict
from importlib.metadata import version
from pathlib import Path

from polyglue.compiler import Compiler
from polyglue.config_document import ConfigValue
from polyglue.config_report import ConfigReport
from polyglue.config_schema import schema_document
from polyglue.config_yaml import read_config_yaml
from polyglue.diagnostic import Diagnostic
from polyglue.diagnostic_catalog import diagnostic
from polyglue.diagnostic_severity import DiagnosticSeverity
from polyglue.project_manifest import ProjectManifest
from polyglue.publication import Publication
from polyglue.semantic_error import SemanticError
from polyglue.source_config import analyze_source_config, load_source_config, manifest_path
from polyglue.source_span import SourceSpan
from polyglue.source_warning import SourceWarning
from polyglue.warnings_as_errors import WarningsAsErrors


def command_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="polyglue", description="PolyGlue interface compiler")
    parser.add_argument("--version", action="version", version=f"%(prog)s {version('polyglue')}")
    commands = parser.add_subparsers(dest="command", required=True)
    analyze = commands.add_parser("analyze-sources", help="Run source-only IDL analysis over a module or project manifest")
    analyze.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a source project or module manifest")
    analyze.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")
    config = commands.add_parser("config", help="Print every setting the files set with its location, and the default name, sources, excludes and output folders")
    config.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a module or project manifest")
    config.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")
    commands.add_parser("schema", help="Print the configuration schema as JSON")
    validate = commands.add_parser("validate", help="Validate a binding plan without writing files")
    generate = commands.add_parser("generate", help="Generate native binding sources")
    support = commands.add_parser("support", help="Copy the support library to the support folder of the project, in place of an older copy")
    support.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a module or project manifest")
    support.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")

    for command in (validate, generate):
        command.add_argument("--config", type=Path, default=Path("polyglue.yaml"), help="Path to a module or project manifest")
        command.add_argument("--target", help="Target to process. Defaults to every target declared in the module YAML")
        command.add_argument("--module", help="Dotted name of one module of a project to process. Defaults to every selected module")
        command.add_argument("--json", action="store_true", help="Emit a JSON result or diagnostic")

    for command in (analyze, validate, generate):
        command.add_argument("--warnings-as-errors", action="store_true", help="Fail when the IDL has a warning, before any file is written")

    generate.add_argument("--output", type=Path, help="Output directory. Defaults to targets.<target>.output, the folder project.output gives the module, or generated beside the module YAML")
    generate.add_argument("--overwrite-owned", action="store_true")
    return parser


def main(argv: list[str] | None = None) -> int:
    options = command_parser().parse_args(argv)
    scope: dict[str, str | None] = {"module": None, "target": None}

    if options.command == "schema":
        print(json.dumps(schema_document(), indent=2))
        return 0

    try:
        if options.command == "config":
            counts = effective_settings(options.config)
            message = "\n".join(f"{scope}: {row['key']} = {json.dumps(row['value'])} ({row['origin']})" for scope, rows in counts.items() for row in rows)
        elif options.command == "support":
            output, files = Compiler.from_file(options.config).copy_support()
            counts = {"output": str(output), "version": version("polyglue"), "files": list(files)}
            message = f"Copied {len(files)} support files of PolyGlue {version('polyglue')} to {output}."
        elif options.command == "analyze-sources":
            result = analyze_source_config(options.config)
            report_warnings(result.warnings, options)
            counts = {"source_files": len(result.units), "declarations": len(result.symbols)}
            message = f"Analyzed {len(result.units)} source files and {len(result.symbols)} declarations."
        else:
            compiler = Compiler.from_file(options.config)
            jobs = generation_jobs(compiler, options)
            report_warnings(compiler.warnings(tuple(module for module, _ in jobs)), options)

            # Every selected plan is validated before any output is written.
            for module, targets in jobs:
                for target in targets:
                    scope.update(module=".".join(module), target=target)
                    compiler.validate(target, module)

            scope.update(module=None, target=None)
            compiler.check_support(jobs)

            if options.command == "validate":
                counts = {"modules": [{"module": ".".join(module), "targets": list(targets)} for module, targets in jobs]}
                message = "\n".join(f"Validated {', '.join(targets)} bindings for {'.'.join(module)}." for module, targets in jobs)
            else:
                results = []
                root = compiler.output_root(options.output)
                manifest = ProjectManifest(root)
                bundles = []

                # Every bundle is rendered before the first file changes, so a failure leaves the code of the whole project as it was.
                for module, targets in jobs:
                    for target in targets:
                        scope.update(module=".".join(module), target=target)
                        bundles.append(compiler.generated_bundle(target, module, root if options.output is not None else compiler.output_folder(target, module), manifest))

                scope.update(module=None, target=None)
                Publication.publish(root, tuple(bundles), folders=compiler.module_folders(), complete=options.output is None and options.module is None and options.target is None, overwrite_owned=options.overwrite_owned)

                for bundle in bundles:
                    results.append({"module": ".".join(bundle.module), "target": bundle.target, "output": str(bundle.folder), "files": list(Compiler.bundle_files(bundle, manifest))})

                counts = {"outputs": results}
                message = "\n".join(f"Generated {len(result['files'])} {result['target']} files for {result['module']} in {result['output']}." for result in results)
    except SemanticError as error:
        if options.json:
            related = sorted((asdict(span) for span in error.related), key=lambda span: (span["source_name"], span["start_offset"], span["end_offset"]))
            print_record(error.diagnostic, error.diagnostic.severity, str(error), scope, error.span, related)
        else:
            span = error.span
            print(f"{span.source_name}:{span.line}:{span.column}: {error.code}: {error}", file=sys.stderr)

            for related in error.related:
                print(f"{related.source_name}:{related.line}:{related.column}: related location", file=sys.stderr)

        return 1
    except WarningsAsErrors:
        return 1

    if options.json:
        print(json.dumps(counts))
    else:
        print(message)

    return 0


# Warnings go to standard error beside the errors, so standard output keeps only the result.
def report_warnings(warnings: tuple[SourceWarning, ...], options: argparse.Namespace) -> None:
    severity = DiagnosticSeverity.ERROR if options.warnings_as_errors else DiagnosticSeverity.WARNING

    for warning in warnings:
        if options.json:
            print_record(diagnostic(warning.code), severity, warning.message, {"module": ".".join(warning.module), "target": None}, warning.span, [])
        else:
            label = "" if options.warnings_as_errors else "warning: "
            print(f"{warning.span.source_name}:{warning.span.line}:{warning.span.column}: {label}{warning.code}: {warning.message}", file=sys.stderr)

    if warnings and options.warnings_as_errors:
        raise WarningsAsErrors


def print_record(entry: Diagnostic, severity: DiagnosticSeverity, message: str, scope: dict[str, str | None], span: SourceSpan, related: list[dict[str, object]]) -> None:
    record = {"code": entry.code, "severity": severity.value, "message": message, "guidance": entry.guidance, "module": scope["module"], "target": scope["target"], "span": asdict(span), "related": related}
    print(json.dumps(record, sort_keys=True), file=sys.stderr)


def generation_jobs(compiler: Compiler, options: argparse.Namespace) -> tuple[tuple[tuple[str, ...], tuple[str, ...]], ...]:
    span = SourceSpan(options.config.as_posix(), 1, 1, 1, 1, 0, 0)
    modules = compiler.modules() if options.module is None else (compiler.select(compiler.modules(), tuple(options.module.split("."))),)
    jobs = []

    for module in modules:
        targets = (options.target,) if options.target is not None else compiler.declared_targets(module)

        if not targets:
            raise SemanticError("TARGET_REQUIRED", f"Choose --target or declare targets in the module YAML of {'.'.join(module)}", span)

        jobs.append((module, targets))

    if options.command == "generate" and options.output is not None:
        if len(modules) > 1:
            raise SemanticError("MODULE_REQUIRED", "Choose --module or use a module YAML when --output is used, because the configuration selects several modules", span)

        if len(jobs[0][1]) > 1:
            raise SemanticError("TARGET_REQUIRED", "Choose --target when --output is used with several declared targets", span)

    if options.command == "validate" or options.output is None:
        compiler.check_outputs(modules)

    return tuple(jobs)


def effective_settings(config: Path) -> dict[str, list[dict[str, ConfigValue]]]:
    path = manifest_path(config)
    root = path.parent
    _, manifests, _ = load_source_config(path)
    document = read_config_yaml(path)
    settings = {}

    if isinstance(document.value, dict) and "modules" in document.value:
        settings["project"] = ConfigReport(document, root).entries()

    for name, manifest in sorted(manifests.items()):
        settings[".".join(name)] = ConfigReport(manifest.document, root).module_entries(manifest)

    return settings
