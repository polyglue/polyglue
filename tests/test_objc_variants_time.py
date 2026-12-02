import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = """
enum Mood { Calm = 0, Busy = 1 }
record Point { x: float64; y: float64; }
variant Entry { Blank; Count: int32; Note: string; Spot: Point; Maybe: optional<int32>; }
variant Flag { Off; Weight: float32; }
record Event { day: date; at: timestamp; took: duration; entry: Entry; later: optional<date>; }
interface Visitor +cpp +objc { visit(event: Event, day: date): Flag; }
interface Timeline +cpp {
    static create(): Timeline;
    echo(entry: Entry): Entry;
    flip(flag: Flag): Flag;
    shift(at: timestamp, by: duration): timestamp;
    later(at: optional<timestamp>): optional<timestamp>;
    dated(): Result<date, Mood>;
}
"""


def generate(tmp_path, source):
    config = tmp_path / "module.yaml"
    config.write_text("module: {name: timeline}\nsources: [timeline.idl]\ntargets:\n  objc: {}\n", encoding="utf-8")
    (tmp_path / "timeline.idl").write_text(source, encoding="utf-8")
    output = tmp_path / "objc"
    Compiler.from_file(config).generate("objc", output)
    return output / "objc"


def read(directory, name):
    return (directory / name).read_text(encoding="utf-8")


def test_objc_variants_are_tagged_classes_that_reject_undeclared_tags(tmp_path):
    objc = generate(tmp_path, SOURCE)

    tag = read(objc, "timeline-entry-tag.h")
    assert "typedef NS_ENUM(uint32_t, TimelineEntryTag) {" in tag
    assert "    TimelineEntryTagMaybe = 4," in tag
    assert "} NS_SWIFT_NAME(EntryTag);" in tag

    header = read(objc, "timeline-entry.h")
    assert '#import "timeline-entry-tag.h"' in header
    assert "@property (nonatomic, readonly) TimelineEntryTag tag;" in header
    assert "@property (nonatomic, readonly, nullable, copy) NSString *note;" in header
    assert "@property (nonatomic, readonly) int32_t count;" in header
    assert "+ (instancetype)blank NS_SWIFT_NAME(blank());" in header
    assert "+ (instancetype)maybe:(NSNumber * _Nullable)value NS_SWIFT_NAME(maybe(_:));" in header
    assert "@class TimelinePoint;" in header

    implementation = read(objc, "timeline-entry.mm")
    assert "if (value.initialized != 1) {" in implementation
    assert implementation.count("        throw RuntimeError(Status::InvalidDescriptor);\n    }\n}") == 2
    assert "capture.requireExactObject(value, [TimelineEntry class]);" in implementation
    assert "result.payload.note = capture.capture(value.note);" in implementation
    assert '[NSException raise:NSInvalidArgumentException format:@"The note case of Entry requires a value"];' in implementation

    plain = read(objc, "timeline-flag.mm")
    assert "polyglue::FloatWord::comparable(storedWeight) == polyglue::FloatWord::comparable(other->storedWeight)" in plain
    assert "fromObjc(TimelineFlag *value) {" in plain
    assert "initialized" not in plain

    umbrella = read(objc, "timeline-objc.h")
    assert '#import "timeline-entry.h"' in umbrella

    timeline = read(objc, "timeline-timeline.mm")
    assert timeline.count("    try {") >= 2


def test_objc_dates_timestamps_and_durations_cross_as_exact_support_classes(tmp_path):
    objc = generate(tmp_path, SOURCE)

    event = read(objc, "timeline-event.h")
    assert "#import <polyglue/objc-time.h>" in event
    assert "@property (nonatomic, readonly, strong) PolyGlueDate *day;" in event
    assert "@property (nonatomic, readonly, strong) PolyGlueTimestamp *at;" in event
    assert "@property (nonatomic, readonly, strong) PolyGlueDuration *took;" in event
    assert "@property (nonatomic, readonly, nullable, strong) PolyGlueDate *later;" in event

    conversions = read(objc, "records-private.h")
    assert "capture.requireObject(value, [PolyGlueTimestamp class]);" in conversions
    assert "[PolyGlueTimestamp timestampWithMicrosecondsSinceEpoch:value.value]" in conversions

    record = read(objc, "timeline-event.mm")
    assert "[PolyGlueDate dateWithDaysSinceEpoch:value.day]" in record
    assert "[PolyGlueDuration durationWithNanoseconds:value.took]" in record
    assert "(value.day).daysSinceEpoch" in record

    timeline = read(objc, "timeline-timeline.h")
    assert "#import <polyglue/objc-time.h>" in timeline
    assert "- (nullable PolyGlueTimestamp *)shift:(PolyGlueTimestamp *)arg1 by:(PolyGlueDuration *)arg2 error:" in timeline
    implementation = read(objc, "timeline-timeline.mm")
    assert "if (arg1 == nil || arg2 == nil || false) {" in implementation
    assert "(arg1).microsecondsSinceEpoch, (arg2).nanoseconds" in implementation

    assert "#import <polyglue/objc-time.h>" in read(objc, "timeline-result-4-date-mood.h")
    visitor = read(objc, "timeline-visitor.mm")
    assert "[PolyGlueDate dateWithDaysSinceEpoch:arg2]" in visitor


@pytest.mark.parametrize(
    ("source", "message"),
    [
        ("variant Entry { Hash: int32; }", "Objective-C variant case conflicts with an NSObject member, the tag property or an ARC convention: Hash"),
        ("variant Entry { Tag: int32; }", "Objective-C variant case conflicts with an NSObject member, the tag property or an ARC convention: Tag"),
        ("variant Entry { NewItem: int32; }", "Objective-C variant case conflicts with an NSObject member, the tag property or an ARC convention: NewItem"),
        ("record EntryTag { x: int32; } variant Entry { Count: int32; }", "Objective-C variant tag symbol is already used: TimelineEntryTag"),
    ],
)
def test_objc_rejects_variant_names_that_collide(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        generate(tmp_path, source)
