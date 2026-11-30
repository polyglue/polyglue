# Source analysis

PolyGlue analyzes local IDL files and their source dependencies. It checks syntax, file-local imports, logical symbols, initial type and value rules, local overloads, explicit specialization aliases and interface inheritance. Complete semantic validation, generated bindings and native runtime checks are tracked in the [specification](../PROJECT.md).

From the repository, set up the locked environment and verify the entry point.

~~~bash
make sync
uv run --locked polyglue --version
~~~

Create a `module.yaml` with a logical name and an explicit source path. Every selected IDL file belongs to this module, so the IDL itself has no module line.

~~~yaml
module:
  name: example
sources:
  - account.idl
~~~

Save this source as `account.idl` next to the manifest.

~~~idl
record Account {
    id: uint64;
}
~~~

~~~bash
uv run --locked polyglue analyze-sources --config path/to/module.yaml --json
~~~

A successful command returns `{"source_files": 1, "declarations": 1}` on standard output. Invalid configuration or IDL returns exit code 1 and a diagnostic on standard error. With `--json`, a diagnostic contains a symbolic code, message, source span and related spans.

## Source manifests

- `module.name` is a case-sensitive logical identifier with optional dot-separated segments. Each segment must be an IDL identifier and cannot be a reserved IDL word. Every source selected by the manifest belongs to this module.
- When `module.name` is omitted, the name is the directory that contains the manifest, with `-` replaced by `_`. A manifest in `user-profile/module.yaml` defines the module `user_profile`. If the directory name is not a valid module name, validation fails and asks for an explicit `module.name`. The `module` mapping can be omitted when it has no settings.
- `module.version` is optional and uses `MAJOR.MINOR.PATCH`.
- `sources` selects files or glob patterns, relative to the manifest. The default is `idl/**/*.idl`.
- `excludes` removes explicitly named or matching files from that selection.
- `dependencies` maps local aliases to entries with `mode: source` and a `path` to a module manifest. An optional `version` must match the dependency's declared version. Dependency aliases leave IDL logical names intact.

A source project can declare `modules`, a list of module manifest paths resolved relative to `polyglue.yaml`. Optional `project` metadata contains a name and version. The analyzer visits every listed module and its transitive source dependencies. With no `--config` argument, it reads `polyglue.yaml` in the current directory.

Module manifests can configure [`targets.cpp.namespace`](native-generation.md), [`targets.kotlin.package`](kotlin-generation.md), and [`targets.objc.module` and `targets.objc.prefix`](objc-generation.md). Source analysis validates the syntax of these settings and resolves declarations by their logical names. Unsupported manifest settings fail validation.

## Local verification

~~~bash
make lint test
make dist
~~~

The test command verifies exact statement and branch coverage for every Python production file and writes `coverage.json` and `coverage.xml`. The distribution command builds the Python wheel from the source distribution under `dist/`.
