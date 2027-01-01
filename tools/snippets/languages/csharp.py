import re
from pathlib import Path

from snippets.chunk import Chunk
from snippets.chunk_kind import ChunkKind
from snippets.generated_module import GeneratedModule
from snippets.languages.c_family import TYPED
from snippets.languages.language import Language, indented, interface, pascal
from snippets.project import Project
from snippets.scoping import Scoping
from snippets.syntax import Syntax
from snippets.toolchain import Toolchain
from snippets.unit import Unit

MODIFIERS = r"(?:\[[^\]]*\]\s+)*(?:(?:public|private|internal|sealed|static|abstract|partial|readonly|unsafe|async|override)\s+)*"
TYPE = rf"{MODIFIERS}(?:class|interface|enum|struct|record(?:\s+struct)?|delegate\s+\S+)\s+(\w+)"
METHOD = rf"(?!(?:if|for|foreach|while|switch|return|throw|new|else|try|do|lock|using|await|var)\b){MODIFIERS}[\w.]+(?:<.*?>+)?(?:\[\])?\??\s+(\w+)\([^=;]*\)\s*(?:\{{|=>)"
NAMESPACES = ["System", "System.Collections.Generic", "System.IO", "System.Linq", "System.Threading", "System.Threading.Tasks"]
# An operation in a generated interface, inside its namespace. Its static helpers have a body, so they never match.
MEMBER = re.compile(r"(?m)^ {8}(?!(?:new )?static|public|internal|private)(\S.*\));$")
# Every snippet has a namespace of its own, so two of them may declare the same class.
NAMESPACE = re.compile(r"(?m)^namespace .*$")
PROJECT = """<Project Sdk="Microsoft.NET.Sdk">

  <PropertyGroup>
    <TargetFramework>net11.0</TargetFramework>
    <Nullable>enable</Nullable>
    <ImplicitUsings>disable</ImplicitUsings>
    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
    <EnableDefaultCompileItems>false</EnableDefaultCompileItems>
    <NoWarn>$(NoWarn);CS1998;CS0219;CS0649;CS0414;CS0169</NoWarn>
  </PropertyGroup>

  <ItemGroup>
    <Compile Include="snippets/*.cs" />
{generated}{hosts}  </ItemGroup>

</Project>
"""


class CSharp(Language):
    name = "csharp"
    target = "csharp"
    scoping = Scoping.UNIQUE
    syntax = Syntax(
        imports=re.compile(r"namespace\b|using\s+(?:static\s+)?[\w.]+(?:\s*=\s*[\w.<>]+)?;"),
        declarations=re.compile(rf"(?:{TYPE})|(?:{METHOD})|private\b"),
        bindings=(re.compile(TYPE), re.compile(METHOD), re.compile(r"(?:using\s+|await\s+)*var\s+\(?(\w+(?:,\s*\w+)*)"), TYPED),
        methods=re.compile(r"\s*(?://.*\n)*public\s+(?:async\s+)?(?!(?:static|sealed|abstract|partial|class|record|enum|interface|readonly|struct|delegate)\b)"),
        prefix=re.compile(r"//|\[\w+(?:\(.*\))?\]$"),
        continuation=re.compile(r"[{})]|(?:else|catch|finally)\b"),
        imported=lambda code: re.findall(r"using\s+(\w+)\s*=", code),
    )

    def variable(self, name: str, kind: str) -> str:
        return f"static {kind} {name} = default!;\n"

    # The usings of new .NET projects are on by default, so a snippet may count on them.
    def source(self, unit: Unit, modules: list[GeneratedModule]) -> str:
        namespaces = NAMESPACES + ([*(module.settings.get("namespace", pascal(module.name)) for module in modules), "PolyGlue"] if modules else [])
        # A snippet that shows a whole file, with its namespace, also shows the generated namespaces it uses.
        whole = NAMESPACE.search(unit.text(ChunkKind.IMPORT)) is not None
        own = NAMESPACE.sub("", unit.text(ChunkKind.IMPORT))
        imports = "".join(f"using {namespace};\n" for namespace in namespaces if f"using {namespace};" not in own and (namespace in NAMESPACES or not whole))
        # The members a method uses are static ones of the class around every snippet.
        members = re.sub(r"(?m)^private (?!static\b)", "private static ", unit.text(ChunkKind.DECLARATION))
        methods = "".join(self.wrapped(unit, modules, number, chunk) for number, chunk in enumerate(unit.methods()))
        statements = f"public static async Task Run()\n{{\n{indented(unit.statements('{'))}}}\n"
        return f"{imports}{own}\nnamespace Snippets.{unit.key()};\n\npublic static class Snippet\n{{\n{indented(members + methods + statements)}}}\n"

    # A C# class names every member of its interfaces, so the class around the method declares the other members as abstract ones.
    def wrapped(self, unit: Unit, modules: list[GeneratedModule], number: int, chunk: Chunk) -> str:
        method = next(iter(chunk.names))
        module, name = interface(unit, modules, method[:1].lower() + method[1:].removesuffix("Async"))
        members = MEMBER.findall((module.output / "csharp" / f"{name}.cs").read_text(encoding="utf-8"))
        others = "".join(f"public abstract {member};\n" for member in members if f" {method}(" not in member)
        return f"public abstract class Methods{number} : {name}\n{{\n{indented(others + chunk.text)}}}\n"

    def check(self, projects: list[Project], work: Path) -> dict[str, str]:
        for project in projects:
            folder = project.folder / "snippets"
            folder.mkdir()
            folders = [*(module.output / "csharp" for module in project.modules), *(module.support / "csharp" for module in project.modules[:1])]
            generated = "".join(f'    <Compile Include="{folder.as_posix()}/**/*.cs" />\n' for folder in folders)
            hosts = "".join(f'    <Compile Include="{path.as_posix()}" />\n' for module in project.modules for path in module.hosts)
            (project.folder / f"{project.folder.name}.csproj").write_text(PROJECT.format(generated=generated, hosts=hosts), encoding="utf-8")

            for unit in project.units:
                (folder / f"{unit.key()}.cs").write_text(self.source(unit, project.imported(unit)), encoding="utf-8")

        references = "".join(f'  <Project Path="{project.folder.name}/{project.folder.name}.csproj" />\n' for project in projects)
        (work / "Snippets.slnx").write_text(f"<Solution>\n{references}</Solution>\n", encoding="utf-8")
        return Toolchain.together(["dotnet", "build", "Snippets.slnx", "--nologo", "--verbosity", "quiet", "-nodeReuse:false", "-p:UseSharedCompilation=false"], work, [unit for project in projects for unit in project.units])
