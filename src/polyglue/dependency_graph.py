from collections.abc import Mapping
from collections.abc import Set as AbstractSet

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


def dependency_closure(graph: Mapping[tuple[str, ...], AbstractSet[tuple[str, ...]]], root: tuple[str, ...], span: SourceSpan) -> frozenset[tuple[str, ...]]:
    if root not in graph:
        raise SemanticError("UNKNOWN_MODULE", f"Unknown module: {'.'.join(root)}", span)

    active = {root}
    completed: set[tuple[str, ...]] = set()
    stack = [(root, iter(sorted(graph[root])))]

    while stack:
        module, dependencies = stack[-1]
        dependency = next(dependencies, None)

        if dependency is None:
            stack.pop()
            active.remove(module)
            completed.add(module)
            continue

        if dependency in completed:
            continue

        if dependency not in graph or dependency in active:
            chain = [name for name, _ in stack]
            chain.append(dependency)
            path = " -> ".join(".".join(name) for name in chain)

            if dependency not in graph:
                raise SemanticError("UNKNOWN_MODULE", f"Missing dependency: {path}", span)

            raise SemanticError("DEPENDENCY_CYCLE", f"Module dependency cycle: {path}", span)

        active.add(dependency)
        stack.append((dependency, iter(sorted(graph[dependency]))))

    completed.remove(root)
    return frozenset(completed)
