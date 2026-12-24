from collections.abc import Mapping
from dataclasses import dataclass

from polyglue.collection_value import CollectionValue
from polyglue.declaration import Declaration
from polyglue.external_type import ExternalType
from polyglue.generic_instance import GenericInstance
from polyglue.resolved_operation import ResolvedOperation
from polyglue.scalar_value import ScalarValue
from polyglue.source_scope import SourceScope
from polyglue.source_span import SourceSpan
from polyglue.source_unit import SourceUnit
from polyglue.source_warning import SourceWarning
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
    # Where each module first names each external type it uses in each position, keyed by the module, the external type and the position.
    external_uses: Mapping[tuple[tuple[str, ...], tuple[str, ...], str], SourceSpan]
    # The external types of every module, by identity.
    external_types: Mapping[tuple[str, ...], ExternalType]
    # The warnings of the selected modules, sorted by location and code.
    warnings: tuple[SourceWarning, ...]
