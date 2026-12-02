import 'dart:ffi';
import 'dart:io';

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

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindings = NativeBindings.attach(library);

  try {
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

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart variants, dates and lists of records passed');
}
