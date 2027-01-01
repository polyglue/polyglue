from dataclasses import dataclass

from polyglue.diagnostic_severity import DiagnosticSeverity


@dataclass(frozen=True, slots=True)
class Diagnostic:
    code: str
    severity: DiagnosticSeverity
    summary: str
    guidance: str
