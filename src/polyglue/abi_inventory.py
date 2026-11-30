import json
from collections.abc import Iterable

from polyglue.abi_field import AbiField
from polyglue.abi_layout import AbiLayout
from polyglue.abi_profile import AbiProfile
from polyglue.abi_type import AbiType
from polyglue.native_plan import NativePlan
from polyglue.native_record import NativeRecord
from polyglue.native_type import NativeType

PROFILES = (AbiProfile("p64", 8, "UINTPTR_MAX == UINT64_MAX"), AbiProfile("p32", 4, "UINTPTR_MAX == UINT32_MAX"))
_SCALARS = {"uint8_t": 1, "int8_t": 1, "uint16_t": 2, "int16_t": 2, "uint32_t": 4, "int32_t": 4, "uint64_t": 8, "int64_t": 8, "float": 4, "double": 8}
_POINTER = "*"

type Member = tuple[str, str, str]


class AbiInventory:
    def __init__(self, plan: NativePlan, imported: Iterable[AbiInventory] = ()) -> None:
        self._sizes: dict[str, dict[str, tuple[int, int]]] = {profile.name: {name: (size, size) for name, size in _SCALARS.items()} for profile in PROFILES}
        types = []

        # Imported layouts are known sizes here, and the defining module's header asserts them.
        for inventory in imported:
            for profile in PROFILES:
                self._sizes[profile.name].update(inventory._sizes[profile.name])

        for profile in PROFILES:
            known = self._sizes[profile.name]
            known[_POINTER] = (profile.pointer_size, profile.pointer_size)
            known["polyglue_abi_header"] = (8, 4)
            known["polyglue_token"] = (32, 8)
            known["polyglue_bytes_view"] = self._struct(profile.name, (("data", "const uint8_t *", _POINTER), ("size", "uint64_t", "uint64_t")))[:2]
            known["polyglue_mutable_bytes_view"] = known["polyglue_bytes_view"]
            known["polyglue_async_payload"] = self._struct(profile.name, (("data", "void *", _POINTER), ("destroy", "function pointer", _POINTER)))[:2]
            known.update({name: (8, 8) for name in ("polyglue_date", "polyglue_timestamp", "polyglue_duration")})

        for definition in plan.enums:
            kind = "flags" if definition.flags else "enum"
            tags = (definition.known_mask,) if definition.flags else tuple(sorted(member.value for member in definition.members))
            types.append(self._typedef(definition.type.c_name, kind, "uint32_t" if definition.flags else "int32_t", tags))

        for array in plan.arrays:
            types.append(self._record_type(array.c_name, "array", "borrowed", (), (("data", f"const {array.array_element.c_name} *", _POINTER), ("count", "uint64_t", "uint64_t"))))

        for item in plan.lists:
            types.append(self._record_type(item.c_name, "list", "borrowed", (), (("elements", "const polyglue_bytes_view *", _POINTER), ("count", "uint64_t", "uint64_t"))))

        for layout in plan.value_layouts:
            if isinstance(layout, NativeRecord):
                types.extend(self._variant(layout) if layout.type.variant else self._record(layout))
            elif layout.record_element is not None:
                types.extend(self._record_list(layout))
            elif layout.set_key is not None:
                types.extend(self._keyed(layout))
            else:
                types.extend(self._optional(layout))

        for result in plan.results:
            types.extend(self._result(result))

        for stream in plan.streams:
            element = stream.stream_element
            assert element is not None
            members = [("kind", "uint32_t", "uint32_t"), ("status", "uint32_t", "uint32_t"), ("value", element.c_name, element.c_name)]

            # An owned element keeps its item in the event until the consumer clears it.
            if element.owned_name:
                members.append(("item", "polyglue_async_payload", "polyglue_async_payload"))

            types.append(self._record_type(f"{stream.stream}_event", "stream-event", "owned" if element.owned_name else "value", (), tuple(members)))

        for interface in plan.interfaces:
            members = [("header", "polyglue_abi_header", "polyglue_abi_header")]

            if interface.ancestors:
                base = f"{interface.ancestors[0].c_name}_table"
                members.append(("base", base, base))

            members.extend((operation.c_name, "function pointer", _POINTER) for operation in interface.operations)
            types.append(self._record_type(f"{interface.c_name}_table", "table", "borrowed", (), members))

        self.types = tuple(types)

    @property
    def profiles(self) -> tuple[AbiProfile, ...]:
        return PROFILES

    def document(self) -> bytes:
        profiles = [{"name": profile.name, "pointer_size": profile.pointer_size} for profile in PROFILES]
        types = [self._entry(abi_type) for abi_type in self.types]
        return (json.dumps({"format": 1, "status": "planned", "profiles": profiles, "types": types}, indent=2) + "\n").encode("utf-8")

    def _entry(self, abi_type: AbiType) -> dict[str, object]:
        entry: dict[str, object] = {"name": abi_type.name, "kind": abi_type.kind, "ownership": abi_type.ownership}

        if abi_type.tags:
            entry["mask" if abi_type.kind == "flags" else "tags"] = list(abi_type.tags)

        layouts = {}

        for layout in abi_type.layouts:
            fields = [{"name": field.name, "type": field.type, "offset": field.offset, "size": field.size, "alignment": field.alignment} for field in layout.fields]
            layouts[layout.profile] = {"size": layout.size, "alignment": layout.alignment, "fields": fields}

        entry["layouts"] = layouts
        return entry

    def _variant(self, variant: NativeRecord) -> list[AbiType]:
        payloads = [field for field in variant.fields if field.type.c_name != "void"]
        tags = tuple(range(len(variant.fields)))
        types = []

        for name, owned in ((variant.type.c_name, False), (variant.type.owned_name, True)):
            if not name:
                continue

            members = []

            for field in payloads:
                payload = (field.type.owned_name if owned else "") or field.type.c_name
                members.append((field.c_name, payload, payload))

            header: list[tuple[str, str, str]] = [("initialized", "uint32_t", "uint32_t")] if owned else []
            header.append(("tag", "uint32_t", "uint32_t"))

            if members:
                for profile in PROFILES:
                    self._sizes[profile.name][f"{name}.payload"] = self._union(profile.name, tuple(members))

                header.append(("payload", "union", f"{name}.payload"))

            types.append(self._record_type(name, "variant", "owned" if owned else "borrowed" if variant.type.owned_name else "value", tags, tuple(header)))

        return types

    def _record(self, record: NativeRecord) -> list[AbiType]:
        ownership = "borrowed" if record.type.owned_name else "value"
        members = tuple((field.c_name, field.type.c_name, field.type.c_name) for field in record.fields)
        types = [self._record_type(record.type.c_name, "record", ownership, (), members)]

        if record.type.owned_name:
            owned = tuple((field.c_name, field.type.owned_name or field.type.c_name, field.type.owned_name or field.type.c_name) for field in record.fields)
            types.append(self._record_type(record.type.owned_name, "record", "owned", (), owned))

        return types

    def _record_list(self, items: NativeType) -> list[AbiType]:
        element = items.record_element
        assert element is not None
        owned = element.owned_name or element.c_name
        view = self._record_type(items.c_name, "list", "borrowed", (), (("items", f"const {element.c_name} *", _POINTER), ("count", "uint64_t", "uint64_t")))
        owner = self._record_type(items.owned_name, "list", "owned", (), (("items", f"{owned} *", _POINTER), ("count", "uint64_t", "uint64_t")))
        return [view, owner]

    # A map crosses as an array of key and value entries, and a set as an array of keys.
    def _keyed(self, keyed: NativeType) -> list[AbiType]:
        key = keyed.set_key
        assert key is not None
        value = keyed.map_value
        types = []
        item = key.c_name
        owned_item = key.owned_name or key.c_name

        if value is not None:
            item = f"{keyed.c_name}_entry"
            owned_item = f"{keyed.c_name}_owned_entry"
            types.append(self._record_type(item, "entry", "borrowed", (), (("key", key.c_name, key.c_name), ("value", value.c_name, value.c_name))))
            owned_key = key.owned_name or key.c_name
            owned_value = value.owned_name or value.c_name
            types.append(self._record_type(owned_item, "entry", "owned", (), (("key", owned_key, owned_key), ("value", owned_value, owned_value))))

        kind = "map" if value is not None else "set"
        types.append(self._record_type(keyed.c_name, kind, "borrowed", (), (("items", f"const {item} *", _POINTER), ("count", "uint64_t", "uint64_t"))))
        types.append(self._record_type(keyed.owned_name, kind, "owned", (), (("items", f"{owned_item} *", _POINTER), ("count", "uint64_t", "uint64_t"))))
        return types

    def _optional(self, optional: NativeType) -> list[AbiType]:
        payload = optional.optional_payload
        assert payload is not None
        ownership = "borrowed" if payload.owned_name else "value"
        owned = payload.owned_name or payload.c_name
        view = self._record_type(optional.c_name, "optional", ownership, (0, 1), (("present", "uint32_t", "uint32_t"), ("value", payload.c_name, payload.c_name)))
        owner = self._record_type(optional.owned_name, "optional", "owned", (0, 1), (("initialized", "uint32_t", "uint32_t"), ("present", "uint32_t", "uint32_t"), ("value", owned, owned)))
        return [view, owner]

    def _result(self, result: NativeType) -> list[AbiType]:
        branches = tuple(zip(("success", "failure"), result.result_arguments, strict=True))
        types = []

        for name, owned in ((result.c_name, False), (result.owned_name, True)):
            members = []

            for label, branch in branches:
                if branch.c_name != "void":
                    branch_name = (branch.owned_name if owned else "") or branch.c_name
                    members.append((label, branch_name, branch_name))

            for profile in PROFILES:
                self._sizes[profile.name][f"{name}.payload"] = self._union(profile.name, tuple(members))

            header = (("initialized", "uint32_t", "uint32_t"), ("tag", "uint32_t", "uint32_t"), ("payload", "union", f"{name}.payload"))
            types.append(self._record_type(name, "result", "owned" if owned else "borrowed", (0, 1), header))

        return types

    def _typedef(self, name: str, kind: str, representation: str, tags: tuple[int, ...]) -> AbiType:
        layouts = []

        for profile in PROFILES:
            size, alignment = self._sizes[profile.name][representation]
            self._sizes[profile.name][name] = (size, alignment)
            layouts.append(AbiLayout(profile.name, size, alignment, ()))

        return AbiType(name, kind, "value", tags, tuple(layouts))

    def _record_type(self, name: str, kind: str, ownership: str, tags: tuple[int, ...], members: Iterable[Member]) -> AbiType:
        return AbiType(name, kind, ownership, tags, self._layouts(name, tuple(members)))

    def _layouts(self, name: str, members: tuple[Member, ...]) -> tuple[AbiLayout, ...]:
        layouts = []

        for profile in PROFILES:
            size, alignment, fields = self._struct(profile.name, members)
            self._sizes[profile.name][name] = (size, alignment)
            layouts.append(AbiLayout(profile.name, size, alignment, fields))

        return tuple(layouts)

    def _struct(self, profile: str, members: tuple[Member, ...]) -> tuple[int, int, tuple[AbiField, ...]]:
        offset = 0
        alignment = 1
        fields = []

        for name, spelling, key in members:
            size, member_alignment = self._sizes[profile][key]
            offset = _round_up(offset, member_alignment)
            fields.append(AbiField(name, spelling, offset, size, member_alignment))
            offset += size
            alignment = max(alignment, member_alignment)

        return _round_up(offset, alignment), alignment, tuple(fields)

    def _union(self, profile: str, members: tuple[Member, ...]) -> tuple[int, int]:
        sizes = [self._sizes[profile][key] for _, _, key in members]
        alignment = max(member_alignment for _, member_alignment in sizes)
        size = max(member_size for member_size, _ in sizes)
        return _round_up(size, alignment), alignment


def _round_up(value: int, alignment: int) -> int:
    return (value + alignment - 1) // alignment * alignment
