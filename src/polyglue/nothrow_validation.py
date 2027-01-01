from polyglue.interface_body import InterfaceBody
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan
from polyglue.syntax_metadata import SyntaxMetadata

NOTHROW = ("swift", "nothrow")


# Swift stops the app when an operation without throws fails, so the annotation only fits calls that Swift makes and never implements, and async calls keep throws for their cancellation.
def check_nothrow(name: str, body: InterfaceBody, metadata: SyntaxMetadata) -> None:
    span = nothrow_span(metadata)
    markers = [marker.language for marker in body.implementations]
    swift_implements = not markers or "swift" in markers

    if span is not None and swift_implements and (body.base is not None or any(not method.static for method in body.methods)):
        raise misplaced(f"{name}, which Swift can implement. Add markers such as +cpp without +swift, or annotate its static operations", span)

    if span is not None and all(method.asynchronous for method in body.methods):
        raise misplaced(f"{name}, which has no synchronous operation of its own", span)

    for method in body.methods:
        method_span = nothrow_span(method.metadata)

        if method_span is None:
            continue

        if method.asynchronous:
            raise misplaced(f"{name}.{method.name}, because an async operation throws when it is cancelled", method_span)

        if swift_implements and not method.static:
            raise misplaced(f"{name}.{method.name}, which Swift can implement. Add markers such as +cpp without +swift to the interface", method_span)


def nothrow_span(metadata: SyntaxMetadata) -> SourceSpan | None:
    return next((annotation.span for annotation in metadata.annotations if annotation.name == NOTHROW), None)


def misplaced(reason: str, span: SourceSpan) -> SemanticError:
    return SemanticError("ANNOTATION_PLACEMENT", f"@swift.nothrow is not allowed on {reason}", span)
