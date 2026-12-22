from collections.abc import Mapping
from dataclasses import dataclass

from polyglue.collection_value import CollectionValue
from polyglue.declaration import Declaration
from polyglue.generic_instance import GenericInstance
from polyglue.resolved_operation import ResolvedOperation
from polyglue.scalar_value import ScalarValue
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.value_reference import ValueReference


@dataclass(frozen=True, slots=True)
class SourceAnalysis:
    units: tuple[SourceUnit, ...]
    symbols: Mapping[tuple[str, ...], Declaration]
    scopes: tuple[SourceScope, ...]
    value_references: Mapping[SourceSpan, ValueReference]
    scalar_values: Mapping[SourceSpan, ScalarValue]
    collection_values: Mapping[SourceSpan, CollectionValue]
    operations: Mapping[tuple[str, ...], tuple[ResolvedOperation, ...]]
    instances: Mapping[str, GenericInstance]
    # Where each module first names each external type it uses, keyed by the module and the external type.
    external_uses: Mapping[tuple[tuple[str, ...], tuple[str, ...]], SourceSpan]
