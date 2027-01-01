from collections.abc import Mapping
from types import MappingProxyType

from polyglue.constant_body import ConstantBody
from polyglue.declaration import Declaration
from polyglue.enum_body import EnumBody
from polyglue.interface_body import InterfaceBody
from polyglue.interface_constant import InterfaceConstant
from polyglue.literal_expression import LiteralExpression
from polyglue.literal_kind import LiteralKind
from polyglue.record_body import RecordBody
from polyglue.semantic_error import SemanticError
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.value_bodies import value_bodies
from polyglue.value_reference import ValueReference


def bind_value_references(units: tuple[SourceUnit, ...], scopes: tuple[SourceScope, ...]) -> Mapping[SourceSpan, ValueReference]:
    bindings: dict[SourceSpan, ValueReference] = {}
    graph: dict[tuple[str, ...], list[tuple[tuple[str, ...], SourceSpan]]] = {}

    for unit, scope in zip(units, scopes, strict=True):
        for owner, declaration in value_bodies(unit):
            body = declaration.body
            if isinstance(body, ConstantBody):
                graph[owner] = []
                pending = [body.value]
            elif isinstance(body, RecordBody):
                pending = [field.default for field in reversed(body.fields) if field.default is not None]
            else:
                continue

            while pending:
                literal = pending.pop()
                if literal.kind == LiteralKind.REFERENCE:
                    reference, target = bind_reference(scope, literal)
                    bindings[literal.span] = reference
                    if isinstance(body, ConstantBody) and isinstance(target.body, ConstantBody):
                        graph[owner].append((reference.declaration, literal.span))
                pending.extend(reversed(literal.children))

    check_cycles(graph)
    return MappingProxyType(bindings)


def bind_reference(scope: SourceScope, literal: LiteralExpression) -> tuple[ValueReference, Declaration | InterfaceConstant]:
    name = literal.reference
    direct, direct_error = try_resolve(scope, name, literal.span)
    member: tuple[ValueReference, Declaration | InterfaceConstant] | None = None
    member_error = None
    if len(name) > 1:
        owner, member_error = try_resolve(scope, name[:-1], literal.span)
        if owner is not None:
            target = scope.symbols[owner]
            if isinstance(target.body, EnumBody):
                if any(item.name == name[-1] for item in target.body.members):
                    member = ValueReference(owner, name[-1]), target
                else:
                    member_error = SemanticError("UNKNOWN_ENUM_MEMBER", f"Unknown enum or flags member: {'.'.join(name)}", literal.span, (target.span,))
            elif isinstance(target.body, InterfaceBody):
                constant = next((item for item in target.body.constants if item.name == name[-1]), None)

                if constant is not None:
                    member = ValueReference((*owner, constant.name)), constant
                else:
                    member_error = SemanticError("UNKNOWN_CONSTANT", f"Unknown interface constant: {'.'.join(name)}", literal.span, (target.span,))

    if direct is not None and member is not None:
        raise SemanticError("AMBIGUOUS_VALUE_REFERENCE", f"Ambiguous value reference: {'.'.join(name)}", literal.span, (scope.symbols[direct].span, member[1].span))
    if direct is not None:
        target = scope.symbols[direct]
        if not isinstance(target.body, ConstantBody):
            raise SemanticError("INVALID_VALUE_REFERENCE", f"Declaration is not a constant: {'.'.join(direct)}", literal.span, (target.span,))
        return ValueReference(direct), target
    if member is not None:
        return member
    if member_error is not None and member_error.code in ("UNKNOWN_ENUM_MEMBER", "UNKNOWN_CONSTANT", "PRIVATE_SYMBOL", "UNDECLARED_DEPENDENCY"):
        raise member_error
    assert direct_error is not None
    raise direct_error


def try_resolve(scope: SourceScope, name: tuple[str, ...], span: SourceSpan) -> tuple[tuple[str, ...] | None, SemanticError | None]:
    try:
        return scope.resolve(name, span), None
    except SemanticError as error:
        if error.code == "AMBIGUOUS_REFERENCE":
            raise
        return None, error


def check_cycles(graph: Mapping[tuple[str, ...], list[tuple[tuple[str, ...], SourceSpan]]]) -> None:
    completed: set[tuple[str, ...]] = set()
    for root in graph:
        if root in completed:
            continue
        active = {root}
        stack = [(root, iter(graph[root]))]
        while stack:
            owner, edges = stack[-1]
            edge = next(edges, None)
            if edge is None:
                stack.pop()
                active.remove(owner)
                completed.add(owner)
                continue
            target, span = edge
            if target in completed:
                continue
            if target in active:
                chain = [name for name, _ in stack] + [target]
                path = " -> ".join(".".join(name) for name in chain)
                raise SemanticError("CONSTANT_CYCLE", f"Constant reference cycle: {path}", span)
            active.add(target)
            stack.append((target, iter(graph[target])))
