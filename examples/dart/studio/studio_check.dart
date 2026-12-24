import 'dart:io';
import 'dart:isolate';
import 'dart:typed_data';

import 'package:studio/studio.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool throws<E extends Object>(void Function() change) {
  try {
    change();
    return false;
  } on E {
    return true;
  }
}

// Keeps the C++ brush it receives and returns it on every call, so C++ proves a Dart implementation can return one reference many times and keep using it.
final class DartCaddy implements Caddy {
  Brush? stored;

  @override
  Brush keep(Brush brush) {
    stored = brush;
    return brush;
  }

  @override
  Brush again() => stored ?? (throw StateError('No brush was kept'));
}

// Paints with its own color, so C++ proves it called each Dart implementation it received in a list or a map.
final class DartPainter implements Painter {
  DartPainter(this.color);

  final String color;

  @override
  String paint() => color;
}

// Returns the brushes twice, the tips as they came and one more slot, so C++ proves Dart received and returned lists, lists of records and maps of its references.
final class DartPacker implements Packer {
  @override
  Kit pack(Kit kit) => Kit([...kit.brushes, ...kit.brushes], kit.tips, {...kit.slots, 'right': kit.brushes.first});

  @override
  List<Brush> line(List<Brush> brushes) => [...brushes.reversed, brushes.first];

  @override
  Grip hold(Grip grip) => switch (grip) {
    GripHeld(value: final brush) => GripTipped(Tip(brush, 5)),
    _ => const GripEmpty(),
  };
}

// Sorts tags by weight and turns each shape into another case, so C++ can prove Dart received and returned lists of records and variants.
final class DartSorter implements Sorter {
  @override
  List<Tag> sort(List<Tag> tags) {
    check(throws<UnsupportedError>(() => tags.add(Tag('late', 0))), 'A received list of records cannot change');
    return [...tags]..sort((left, right) => left.weight.compareTo(right.weight));
  }

  @override
  Shape flip(Shape shape, PolyGlueDate day) {
    check(day == PolyGlueDate(2024, 2, 29) && day.toString() == '2024-02-29', 'Dart receives the leap day C++ passes');
    return switch (shape) {
      ShapeLabel(value: final text) => ShapeCircle(Tag(text, text.length)),
      ShapeCircle(value: final tag) => ShapeLabel(tag.label),
      ShapeRatio(value: final ratio) => ShapeRatio(-ratio),
      ShapeEmpty() => const ShapeEmpty(),
    };
  }
}

void checkTime() {
  check(
    Voucher('spring') ==
        Voucher(
          'spring',
          day: FieldValue(PolyGlueDate(2028, 2, 29)),
          opens: FieldValue(PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.from(-1))),
          lasts: FieldValue(PolyGlueDuration.fromDuration(const Duration(minutes: 90))),
          stamp: FieldValue(Uint8List.fromList([0, 127, 255])),
          expires: FieldValue(PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('253402300799999999'))),
          grace: FieldValue(PolyGlueDuration.fromNanoseconds(-(BigInt.one << 63))),
          seal: FieldValue(Uint8List.fromList([1, 2])),
        ),
    'A voucher takes the exact defaults of its dates, times and bytes',
  );
  check(PolyGlueDate.fromDaysSinceEpoch(PolyGlueDate.minDays).toString() == '0001-01-01', 'The first date is 0001-01-01');
  check(PolyGlueDate.fromDaysSinceEpoch(PolyGlueDate.maxDays).toString() == '9999-12-31', 'The last date is 9999-12-31');
  check(PolyGlueDate(1970, 1, 1).daysSinceEpoch == 0 && PolyGlueDate(1969, 12, 31).daysSinceEpoch == -1, 'Dates count days from 1970-01-01');
  check(throws<ArgumentError>(() => PolyGlueDate(2023, 2, 29)), 'A date that is not in the calendar is rejected');
  check(throws<RangeError>(() => PolyGlueDate.fromDaysSinceEpoch(PolyGlueDate.maxDays + 1)), 'A date after year 9999 is rejected');
  check(PolyGlueDuration.fromDuration(const Duration(milliseconds: 1500)).nanoseconds == BigInt.from(1500000000), 'A Dart Duration converts to exact nanoseconds');
  check(throws<ArgumentError>(() => PolyGlueDuration.fromNanoseconds(BigInt.one).toDuration()), 'A duration finer than a microsecond is not rounded');
  check(throws<RangeError>(() => PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('9223372036854775808'))), 'A timestamp outside 64 bits is rejected');
}

// Calls release to free a studio at once, as an application does for something heavy such as a camera or a connection. A second release does nothing, and a later call fails.
void checkRelease() {
  final before = Studio.live();
  final studio = Studio.create();
  check(Studio.live() == before + 1, 'C++ creates a studio');

  studio.release();
  check(Studio.live() == before, 'Release destroys the C++ studio at once');
  studio.release();

  try {
    studio.reverse([]);
    throw StateError('A call through a released reference must fail');
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.staleHandle, 'A call through a released reference fails with a stale handle');
  }
}

// Creates a studio and drops it without release, so only the collector can free it.
@pragma('vm:never-inline')
void dropStudio() {
  check(Studio.create().reverse([Tag('one', 1)]).single == Tag('one', 1), 'A studio nobody releases still works');
}

// Allocates until the collector drops the studio and its native finalizer releases the C++ object, which never runs Dart code.
Future<void> checkCollection() async {
  final before = Studio.live();
  dropStudio();
  final deadline = DateTime.now().add(const Duration(seconds: 30));
  var garbage = <Object>[];

  while (Studio.live() != before) {
    if (DateTime.now().isAfter(deadline)) {
      throw StateError('The collector must release a studio nobody released');
    }

    garbage = List<Object>.generate(1 << 16, (index) => Tag('garbage', index));
    await Future<void>.delayed(const Duration(milliseconds: 1));
  }

  check(garbage.isNotEmpty, 'The check allocated garbage');
}

// A worker isolate uses the module first, so C++ creates the palette there. Closing the worker withdraws its offer, so the next call creates the palette again on the main isolate.
Future<int> createInWorker() => Isolate.run(() async {
  try {
    return Studio.paletteCreated() + Studio.paletteCreated();
  } finally {
    await PolyGlue.close();
  }
});

// The waiting main isolate gives its thread back to the VM, which runs the worker on it. The palette still belongs to the main isolate, so the call waits for the main isolate instead of being taken for its own.
Future<int> createdOnMain() => Isolate.run(() async {
  try {
    return Studio.paletteCreated();
  } finally {
    await PolyGlue.close();
  }
});

// C++ calls each service first, so the generated code creates the Dart class the IDL names once, and a failing constructor reports its message.
Future<void> checkCreation() async {
  check(await createInWorker() == 2, 'C++ creates the Dart palette once on the worker isolate');
  check(!ServiceRegistry.contains<Palette>(), 'Closing the worker clears the palette it created');
  check(Studio.paletteCreated() == 1 && Studio.paletteCreated() == 1, 'C++ creates the palette again on the main isolate after the worker detached');

  for (var round = 0; round < 50; round++) {
    check(await createdOnMain() == 1, 'A worker isolate on the thread the main isolate left calls the palette of the main isolate');
  }

  check(identical(Studio.palette(), Studio.palette()) && Studio.palette().created() == 1, 'The palette C++ returns is the Dart object the isolate created');
  check(Studio.frameFailure() == 'Creating DartFrame for studio.Frame failed: Bad state: the frame has no nail', 'A failing constructor reports its message');
  check(Studio.frameFailure().endsWith('A failed creation is not retried, so set the service in its slot, or fix the implementation and restart the app'), 'A failed creation is not retried');
}

Future<void> main() async {
  try {
    await checkCreation();
    checkTime();
    checkRelease();
    await checkCollection();
    final studio = Studio.create();

    final tags = studio.reverse([Tag('one', 1), Tag('two', 2), Tag('three', 3)]);
    check(tags.length == 3 && tags.first == Tag('three', 3) && tags.last == Tag('one', 1), 'C++ reverses a list of records');
    check(throws<UnsupportedError>(() => tags.add(Tag('four', 4))), 'A received list of records cannot change');
    check(studio.reverse([]).isEmpty, 'An empty list of records round-trips');

    final low = PolyGlueUuid.parse('00000000-0000-4000-8000-0000000000ff');
    final high = PolyGlueUuid.parse('FF000000-0000-4000-8000-000000000001');
    final newest = studio.newest({low, high}, low);
    check(newest == high && newest.bytes.first == 0xff && newest.bytes.last == 0x01, 'A uuid keeps its 16 network-order bytes');
    check(newest.toString() == 'ff000000-0000-4000-8000-000000000001', 'A uuid prints its canonical lowercase form');
    check(throws<FormatException>(() => PolyGlueUuid.parse('ff000000-0000-4000-8000-00000000000g')), 'An invalid uuid text is rejected before it crosses');

    final firstStart = PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('-9223372036854775808'));
    final lengths = [PolyGlueDuration.fromNanoseconds(BigInt.from(-7)), PolyGlueDuration.fromNanoseconds(BigInt.one)];
    final oak = {'oak'};
    final oakTable = {'oak': 2};
    final agenda = Agenda([PolyGlueDate(1, 1, 1), PolyGlueDate(9999, 12, 31)], [firstStart], lengths, [low, high, low], [oak, <String>{}], [oakTable, <String, int>{}]);
    final planned = studio.plan(agenda);
    final orderedValues = planned.days.first == PolyGlueDate(9999, 12, 31) && planned.lengths.first == lengths.last && planned.ids.length == 3;
    check(orderedValues && planned.groups.first.isEmpty && planned.tables.last['oak'] == 2, 'Lists of dates, instants, durations, uuid values, sets and maps keep every element in order');
    check(studio.plan(planned) == agenda, 'A list keeps duplicate ids, and a second reverse restores the agenda');

    final earliest = PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('-9223372036854775808'));
    final longest = PolyGlueDuration.fromNanoseconds(BigInt.parse('9223372036854775807'));
    final first = [Tag('b', 2)];
    final third = [Tag('c', 3), Tag('d', 4)];
    final empty = <Tag>[];
    final groups = [first, empty, third];
    final event = Event(PolyGlueDate(2026, 12, 1), earliest, longest, ShapeLabel('note'), [Tag('a', 1)], groups, [Tag('e', 5), null]);
    check(studio.echo(event) == event, 'A record with dates, a variant and nested lists round-trips exactly');

    check(studio.describe(ShapeCircle(Tag('dot', 1))) == 'circle dot', 'C++ reads the circle case');
    check(studio.describe(ShapeLabel('hello')) == 'label hello', 'C++ reads the label case');
    check(studio.describe(const ShapeRatio(0.5)) == 'ratio 500', 'C++ reads the ratio case');
    check(studio.describe(const ShapeEmpty()) == 'empty', 'C++ reads the case without payload');

    check(studio.nextDay(PolyGlueDate(1999, 12, 31)) == PolyGlueDate(2000, 1, 1), 'C++ adds a day across a year');
    check(studio.nextDay(PolyGlueDate(1969, 12, 31)) == PolyGlueDate(1970, 1, 1), 'C++ adds a day before the epoch');
    final later = studio.later(PolyGlueTimestamp.fromMicrosecondsSinceEpoch(BigInt.parse('-9223372036854775807')), PolyGlueDuration.fromNanoseconds(BigInt.from(3000)));
    check(later.microsecondsSinceEpoch == BigInt.parse('-9223372036854775804'), 'A timestamp near the 64-bit minimum stays exact');
    check(studio.later(PolyGlueTimestamp.fromDateTime(DateTime.utc(2026, 12, 1)), PolyGlueDuration.fromDuration(const Duration(days: 1))).toDateTime() == DateTime.utc(2026, 12, 2), 'A timestamp converts to and from a UTC DateTime');

    final events = studio.events(3);
    final last = events[2];
    check(events.length == 3 && last.day == PolyGlueDate.fromDaysSinceEpoch(2) && last.at.microsecondsSinceEpoch == BigInt.two && last.took.nanoseconds == -BigInt.two, 'C++ returns a list of records with dates and times');
    check(last.shape == ShapeCircle(Tag('tag2', 2)) && last.tags.length == 2 && last.groups.length == 2 && last.groups[0].single == Tag('tag2', 2) && last.groups[1].isEmpty, 'Nested lists of records arrive in order');
    check(last.maybe.length == 2 && last.maybe[0] == Tag('tag2', 2) && last.maybe[1] == null, 'A list of optional records keeps an absent element');

    final sorted = studio.sortWith(DartSorter(), [Tag('heavy', 9), Tag('light', 1), Tag('middle', 5)]);
    check(sorted.map((tag) => tag.label).join(',') == 'light,middle,heavy', 'C++ passes a list of records to a Dart implementation and receives its list');
    check(studio.flipWith(DartSorter(), ShapeLabel('abc')) == ShapeCircle(Tag('abc', 3)), 'C++ passes a variant and a date to Dart and receives a variant');
    check(studio.flipWith(DartSorter(), const ShapeEmpty()) == const ShapeEmpty(), 'A case without payload crosses both ways');

    final caddy = DartCaddy();
    check(studio.carry(caddy) == 'swish swish swish' && caddy.again().stroke() == 'swish', 'A Dart implementation returns the same C++ reference three times and keeps using it');

    final dab = studio.brush('dab');
    final flick = studio.brush('flick');
    final kit = studio.kit(Kit([dab, flick], [Tip(flick, 3)], {'a': dab}));
    final sounds = kit.brushes.map((brush) => brush.stroke()).join(',');
    check(sounds == 'flick,dab,dab' && kit.tips.single.brush.stroke() == 'flick' && kit.slots.keys.join(',') == 'a,spare' && kit.slots['spare']?.stroke() == 'dab', 'Lists, lists of records and maps of C++ references cross both ways');
    check(studio.packUp(DartPacker()) == 'swish,swish|flick:2|left:swoop,right:swish|drag,tap,tap|sweep:5', 'A Dart implementation receives lists, lists of records and maps of C++ references and returns them, some twice');
    final tipped = studio.regrip(GripHeld(dab));
    final held = studio.regrip(GripTipped(Tip(flick, 2)));
    final made = studio.regrip(const GripEmpty());
    check(tipped is GripTipped && tipped.value.brush.stroke() == 'dab' && held is GripHeld && held.value.stroke() == 'flick' && made is GripHeld && made.value.stroke() == 'dot', 'Variant cases that hold C++ references cross both ways');
    final spare = studio.regrip(GripBundle([dab, flick]));
    final bundle = studio.regrip(spare);
    final alone = studio.regrip(const GripSpare(null));
    check(spare is GripSpare && spare.value?.stroke() == 'flick' && bundle is GripBundle && bundle.value.map((brush) => brush.stroke()).join(',') == 'flick,dot' && alone is GripBundle && alone.value.length == 1, 'Variant cases with an optional and a list of C++ references cross both ways');
    check(studio.regrip(GripBundle([])) == const GripSpare(null), 'Empty optional and list cases cross');
    final tiers = studio.regrip(GripBoard({'front': dab}));
    final front = [dab];
    final back = [flick];
    final board = studio.regrip(GripTiers([front, back]));
    check(tiers is GripTiers && tiers.value.single.single.stroke() == 'dab' && board is GripBoard && board.value['0']?.stroke() == 'dab' && board.value['1']?.stroke() == 'flick', 'Variant cases with a map and nested lists of references cross both ways');
    final picked = studio.regrip(GripPick(Result<Brush, String>.success(dab)));
    final refused = studio.regrip(GripPick(Result<Brush, String>.failure('late')));
    check(picked is GripPick && picked.value.isSuccess && picked.value.value.stroke() == 'dab' && refused is GripPick && !refused.value.isSuccess && refused.value.error == 'late in C++', 'Variant cases with a result cross both ways');
    final blob = studio.regrip(GripBlob(PolyGlueData.copyOf(Uint8List.fromList([5, 6]))));
    check(blob is GripBlob && blob.value.toBytes().join(',') == '5,6', 'Variant cases with a DataRef cross both ways');
    final lined = studio.line([dab, flick]);
    final hung = studio.hang({'low': flick});
    final red = DartPainter('red');
    check(studio.paintAll([red, DartPainter('blue')], {'b': red, 'a': DartPainter('green')}) == 'red,blue,a:green,b:red', 'C++ calls Dart implementations it receives in a list and a map');
    check(lined.map((brush) => brush.stroke()).join(',') == 'flick,dab' && hung.keys.join(',') == 'low,top' && hung['top']?.stroke() == 'dot' && hung['low']?.stroke() == 'flick', 'Direct lists and maps of C++ references cross both ways');
  } finally {
    await PolyGlue.close();
  }

  stdout.writeln('Dart variants, dates and lists of records passed');
}
