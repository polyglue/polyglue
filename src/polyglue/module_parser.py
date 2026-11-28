from lark import Tree

from polyglue.import_declaration import ImportDeclaration
from polyglue.metadata_parser import parse_metadata
from polyglue.module_header import ModuleHeader
from polyglue.source_span import SourceSpan


def parse_module_header(tree: Tree, source_name: str) -> ModuleHeader:
    module = next(tree.find_data("module_decl"))
    qualified_name = module.children[-1]
    name = tuple(str(part) for part in qualified_name.children)
    imports = []

    for declaration in tree.find_data("import_decl"):
        path = [str(declaration.children[0])]
        alias = None
        members = ()

        for suffix in declaration.children[1:]:
            if suffix.data == "import_segment":
                path.append(str(suffix.children[0]))
            elif suffix.data == "import_alias":
                alias = str(suffix.children[0])
            else:
                members = tuple(str(member) for member in suffix.children)

        span = SourceSpan.from_tree(source_name, declaration)
        imports.append(ImportDeclaration(tuple(path), alias, members, span))

    return ModuleHeader(name, tuple(imports), parse_metadata(module, source_name))
