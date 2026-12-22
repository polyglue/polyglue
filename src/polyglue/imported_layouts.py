from dataclasses import replace

from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType


# The glue of a module that imports others reads and writes the values of its dependencies through their word layouts, so it renders their codecs too.
class ImportedLayouts:
    # Two dependencies may share a dependency of their own, so each imported layout is kept once. An importing module never declares a dependency's layout again.
    @staticmethod
    def merge(plan: NativePlan, imported: list[NativePlan]) -> NativePlan:
        if not imported:
            return plan

        def unique(own: tuple, items: list) -> tuple:
            picked = {}

            for item in items:
                picked.setdefault(ImportedLayouts.c_name(item), item)

            return (*picked.values(), *own)

        layouts = unique(plan.value_layouts, [layout for other in imported for layout in other.value_layouts])
        results = unique(plan.results, [result for other in imported for result in other.results])
        arrays = unique(plan.arrays, [array for other in imported for array in other.arrays])
        # An imported record converts its external types here too, through the adapters its own module names.
        adapters = {identity: mapping for other in (*imported, plan) for identity, mapping in other.adapters.items()}
        return replace(plan, value_layouts=layouts, results=results, arrays=arrays, adapters=adapters)

    @staticmethod
    def c_name(layout: NativeRecord | NativeType) -> str:
        return layout.type.c_name if isinstance(layout, NativeRecord) else layout.c_name
