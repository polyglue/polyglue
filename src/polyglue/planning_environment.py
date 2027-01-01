from collections.abc import Callable

from polyglue.planned_template import PlannedTemplate


# A backend plans its files through the same calls it uses to render them. This environment answers those calls without loading or rendering any template.
class PlanningEnvironment:
    def __init__(self) -> None:
        self.filters: dict[str, Callable[..., object]] = {}
        self.globals: dict[str, object] = {}

    def get_template(self, name: str) -> PlannedTemplate:
        return PlannedTemplate()
