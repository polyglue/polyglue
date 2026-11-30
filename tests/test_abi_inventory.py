import ctypes
import json

from polyglue.compiler import Compiler

SOURCE = """
enum State { Open = 1, Closed = -2 }
flags Rights { Read = 1, Write = 4 }
enum Failure { Missing = 1 }
record Inner { flag: bool; small: int8; wide: uint64; ratio: float32; }
record Item { name: string; data: bytes; inner: Inner; state: State; rights: Rights; maybe: optional<Inner>; values: array<int16>; names: list<string>; states: list<State>; count: int32 = 3; }
interface Store { save(item: Item): Result<Item, Failure>; peek(): optional<int64>; async load(id: uint64): Item; clear(): Result<void, Failure>; }
"""
SCALARS = {"uint8_t": ctypes.c_uint8, "int8_t": ctypes.c_int8, "uint16_t": ctypes.c_uint16, "int16_t": ctypes.c_int16, "uint32_t": ctypes.c_uint32, "int32_t": ctypes.c_int32, "uint64_t": ctypes.c_uint64, "int64_t": ctypes.c_int64, "float": ctypes.c_float, "double": ctypes.c_double}


class AbiHeader(ctypes.Structure):
    _fields_ = (("abi_version", ctypes.c_uint32), ("struct_size", ctypes.c_uint32))


class BytesView(ctypes.Structure):
    _fields_ = (("data", ctypes.c_void_p), ("size", ctypes.c_uint64))


def generated_inventory(tmp_path):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: demo}\nsources: [main.idl]\n", encoding="utf-8")
    (tmp_path / "main.idl").write_text(SOURCE, encoding="utf-8")
    output = tmp_path / "generated"
    Compiler.from_file(config).generate("cpp", output)
    return json.loads((output / "polyglue-abi.json").read_text(encoding="utf-8")), (output / "polyglue-native.h").read_text(encoding="utf-8")


def test_inventory_records_width_alignment_offset_ownership_and_tags(tmp_path):
    inventory, header = generated_inventory(tmp_path)
    types = {entry["name"]: entry for entry in inventory["types"]}

    assert inventory["status"] == "planned"
    assert [profile["name"] for profile in inventory["profiles"]] == ["p64", "p32"]
    assert types["polyglue_demo_enum_state"]["tags"] == [-2, 1]
    assert types["polyglue_demo_flags_rights"]["mask"] == [5]
    assert types["polyglue_demo_value_inner"]["ownership"] == "value"
    inner = types["polyglue_demo_value_inner"]["layouts"]["p64"]
    assert (inner["size"], inner["alignment"]) == (24, 8)
    assert [(field["name"], field["type"], field["offset"], field["size"], field["alignment"]) for field in inner["fields"]] == [("flag", "uint8_t", 0, 1, 1), ("small", "int8_t", 1, 1, 1), ("wide", "uint64_t", 8, 8, 8), ("ratio", "float", 16, 4, 4)]
    assert (types["polyglue_demo_value_item"]["ownership"], types["polyglue_owned_polyglue_demo_value_item"]["ownership"]) == ("borrowed", "owned")
    assert [field["offset"] for field in types["polyglue_demo_array_int16"]["layouts"]["p32"]["fields"]] == [0, 8]
    assert types["polyglue_demo_optional_value_inner"]["tags"] == [0, 1]
    assert types["polyglue_demo_interface_store_table"]["layouts"]["p32"]["size"] == 24
    assert {entry["kind"] for entry in inventory["types"]} == {"enum", "flags", "array", "list", "record", "optional", "result", "table"}
    assert "#if UINTPTR_MAX == UINT64_MAX\n" in header
    assert 'POLYGLUE_DEMO_NATIVE_STATIC_ASSERT(offsetof(polyglue_demo_value_inner, wide) == 8u, "polyglue_demo_value_inner.wide offset");' in header


def test_host_ffi_layouts_match_the_inventory(tmp_path):
    inventory, _ = generated_inventory(tmp_path)
    profile = "p64" if ctypes.sizeof(ctypes.c_void_p) == 8 else "p32"
    host = {"polyglue_abi_header": AbiHeader, "polyglue_bytes_view": BytesView, "polyglue_token": ctypes.c_uint64 * 4} | SCALARS
    alignments = {1: ctypes.c_uint8, 2: ctypes.c_uint16, 4: ctypes.c_uint32, 8: ctypes.c_uint64}

    for entry in inventory["types"]:
        layout = entry["layouts"][profile]

        if not layout["fields"]:
            host[entry["name"]] = SCALARS["uint32_t" if entry["kind"] == "flags" else "int32_t"]
            continue

        fields = []

        for field in layout["fields"]:
            if field["type"] == "union":
                field_type = alignments[field["alignment"]] * (field["size"] // field["alignment"])
            elif field["type"].endswith("*") or field["type"] == "function pointer":
                field_type = ctypes.c_void_p
            else:
                field_type = host[field["type"]]

            fields.append((field["name"], field_type))

        structure = type(entry["name"], (ctypes.Structure,), {"_fields_": fields})
        host[entry["name"]] = structure
        assert (ctypes.sizeof(structure), ctypes.alignment(structure)) == (layout["size"], layout["alignment"]), entry["name"]
        assert [getattr(structure, field["name"]).offset for field in layout["fields"]] == [field["offset"] for field in layout["fields"]], entry["name"]
