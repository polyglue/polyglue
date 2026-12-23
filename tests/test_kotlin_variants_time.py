import pytest
from native_headers import read_header

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def module(tmp_path, source: str, kotlin: str = "") -> Compiler:
    tmp_path.mkdir(parents=True, exist_ok=True)
    config = tmp_path / "module.yaml"
    targets = f"targets:\n  kotlin: {{{kotlin}}}\n" if kotlin else ""
    config.write_text(f"module: {{name: demo}}\nsources: [demo.idl]\n{targets}", encoding="utf-8")
    (tmp_path / "demo.idl").write_text(source, encoding="utf-8")
    return Compiler.from_file(config)


def test_kotlin_variants_are_sealed_classes_tagged_in_both_directions(tmp_path):
    source = "interface Reminder +cpp +kotlin { remind(at: int32): int32; } record Meeting { title: string; at: int64; } variant Slot { Free; Busy: string; Booked: Meeting; Bell: Reminder; Raw: bytes; } interface Planner +cpp { echo(slot: Slot): Slot; maybe(slot: optional<Slot>): optional<Slot>; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("kotlin", output)
    variant = (output / "kotlin/demo/Slot.kt").read_text(encoding="utf-8")
    shim = (output / "demo-kotlin.cpp").read_text(encoding="utf-8")

    assert "public sealed class Slot {" in variant
    assert "public data object `Free` : Slot()" in variant
    assert "public data class `Booked`(val value: `demo`.Meeting) : Slot()" in variant
    assert "override fun equals(other: kotlin.Any?): kotlin.Boolean = other is `Raw` && PolyGlueSnapshot.same(`storedValue`, other.`storedValue`)" in variant
    assert "3L -> Slot.`Bell`(ReminderBinding.read(words, offset + 1, polyglueExchange))" in variant
    assert "else -> throw polyglue.support.PolyGlueRuntimeError(polyglue.support.PolyGlueStatus.InvalidDescriptor)" in variant
    assert "is Slot.`Free` -> words[offset] = 0L" in variant
    assert "ReminderBinding.write(value.value, polyglueExchange).copyInto(words, offset + 1)" in variant
    assert "value.tag = 3;" in shim
    assert "switch (value.tag) {" in shim
    assert "demo_slot& value) noexcept" in shim


def test_variant_words_hold_the_tag_and_the_widest_case(tmp_path):
    source = "interface Reminder +cpp { remind(): int32; } record Pair { left: int64; right: int64; } variant Slot { Free; Both: Pair; Bell: Reminder; } interface Planner +cpp { echo(slot: Slot): Slot; }"
    compiler = module(tmp_path, source)
    plan, _, profile, _, _, _ = compiler.prepare("kotlin", None)
    slot = next(record for record in plan.records if record.type.variant)

    assert profile.layout.width(slot.type) == 5
    assert profile.layout.checks(slot.type) == ((0, 2),)


def test_cpp_variants_bind_interface_payloads_through_the_provider_scope(tmp_path):
    source = "interface Reminder { remind(): int32; } variant Slot { Free; Bell: Reminder; } interface Planner { echo(slot: Slot): Slot; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("cpp", output)
    header = read_header(output / "demo.hpp")

    assert "toNative(const ::demo::Slot& value, ::polyglue::detail::ProviderScope& providers)" in header


def test_kotlin_maps_dates_instants_and_durations_to_java_time(tmp_path):
    source = "record Meeting { day: date; start: timestamp; length: duration; } interface Planner { shift(meeting: Meeting, by: duration): optional<timestamp>; }"
    output = tmp_path / "bundle"
    module(tmp_path, source).generate("kotlin", output)
    record = (output / "kotlin/demo/Meeting.kt").read_text(encoding="utf-8")
    interface = (output / "kotlin/demo/Planner.kt").read_text(encoding="utf-8")

    assert "val `day`: java.time.LocalDate," in record
    assert "polyglue.support.kotlin.decodeTimestamp(words[offset + 1])" in record
    assert "words[offset + 2] = polyglue.support.kotlin.encodeDuration(value.`length`)" in record
    assert "fun `shift`(`meeting`: Meeting, `by`: java.time.Duration): java.time.Instant?" in interface
    assert (output / "support/kotlin/PolyGlueTime.kt").is_file()


@pytest.mark.parametrize("day", ["list<optional<date>>", "map<string, date>"])
def test_kotlin_time_types_need_an_android_floor_with_java_time(tmp_path, day):
    source = f"interface Calendar {{ next(day: {day}): int32; }}"

    with pytest.raises(SemanticError, match="java.time, which needs Android API 26, but targets.kotlin.min_sdk is 24") as error:
        module(tmp_path / "time", source, "min_sdk: 24").generate("kotlin", tmp_path / "time/bundle")

    assert error.value.code == "KOTLIN_SDK_FLOOR"

    with pytest.raises(SemanticError, match="java.time"):
        module(tmp_path / "ticks", "interface Clock +cpp { ticks(): Stream<timestamp>; }", "min_sdk: 24").generate("kotlin", tmp_path / "ticks/bundle")

    assert module(tmp_path / "plain", "interface Counter { next(value: int32): int32; }", "min_sdk: 21").generate("kotlin", tmp_path / "plain/bundle")


@pytest.mark.parametrize("value", ["20", "true", "'26'"])
def test_kotlin_min_sdk_must_be_an_api_level(tmp_path, value):
    with pytest.raises(SemanticError, match="targets.kotlin.min_sdk must be an integer of at least 21") as error:
        module(tmp_path, "interface Counter { next(value: int32): int32; }", f"min_sdk: {value}").validate("kotlin")

    assert error.value.code == "CONFIG_VALUE"
