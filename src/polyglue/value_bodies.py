from collections.abc import Iterator

from polyglue.declaration import Declaration
from polyglue.interface_body import InterfaceBody
from polyglue.interface_constant import InterfaceConstant
from polyglue.source_unit import SourceUnit


# Every declaration of a module in order, each followed by the constants its interface groups, which are named after the interface.
def value_bodies(unit: SourceUnit) -> Iterator[tuple[tuple[str, ...], Declaration | InterfaceConstant]]:
    for declaration in unit.declarations:
        identity = (*unit.header.name, declaration.name)
        yield identity, declaration

        if isinstance(declaration.body, InterfaceBody):
            yield from (((*identity, constant.name), constant) for constant in declaration.body.constants)
