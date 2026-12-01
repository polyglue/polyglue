import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_keyed/polyglue.dart';
import 'package:polyglue_generated_keyed/src/support/record_list_codec.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool throws<E>(void Function() change) {
  try {
    change();
    return false;
  } on E {
    return true;
  }
}

// Counts words into a map and filters a set of colors, so C++ can prove Dart received and returned sets and maps.
final class DartCounter implements Counter {
  @override
  Map<String, int> count(List<String> words) {
    final counts = <String, int>{};

    for (final word in words) {
      counts[word] = (counts[word] ?? 0) + 1;
    }

    return counts;
  }

  @override
  Set<Color> keep(Set<Color> colors) {
    check(throws<UnsupportedError>(() => colors.add(Color.Red)), 'A received set cannot change');
    return colors.where((color) => color != Color.Blue).toSet();
  }
}

// An odd-length label puts the int32 and float64 arrays after it at unaligned offsets inside the packed value.
Sample sample(String label, List<int> values, List<double> weights) => Sample(label, Int32List.fromList(values), Float64List.fromList(weights));

void checkDuplicates() {
  check(throws<PolyGlueError>(() => distinctSet(['a', 'b', 'a'])), 'A repeated key from native code is rejected');
  check(throws<PolyGlueError>(() => distinctMap([const MapEntry('a', 1), const MapEntry('a', 2)])), 'A repeated map key from native code is rejected');
  check(distinctSet(['a', 'b']).length == 2 && throws<UnsupportedError>(() => distinctSet(['a']).add('b')), 'Distinct keys build a set that cannot change');
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindings = NativeBindings.attach(library);

  try {
    checkDuplicates();
    final keeper = Keeper.create();

    try {
      final first = sample('abc', [1, -2, 2147483647], [0.5, -0.0]);
      final second = sample('odd', [-2147483648], [1e300]);
      final evens = {BigInt.two, BigInt.parse('-9223372036854775808')};
      final none = <BigInt>{};
      final grouped = {'even': evens, 'none': none};
      final shelf = Shelf(
        {'apple', 'pear', ''},
        {'apple': 2, 'pear': -1},
        {BigInt.zero, BigInt.parse('18446744073709551615')},
        {Color.Green, Color.Red},
        {7: first, -7: second},
        grouped,
        [first, second],
      );
      final echoed = keeper.echo(shelf);
      check(echoed == shelf, 'A record with sets, maps, nested sets and samples round-trips exactly');
      check(echoed.samples[7]!.values[2] == 2147483647 && echoed.samples[-7]!.weights[0] == 1e300, 'Arrays after an odd-length string keep their values');
      check(echoed.history[0].weights[1].isNegative && echoed.history[0].label == 'abc', 'A list of samples keeps -0 and its labels');
      check(throws<UnsupportedError>(() => echoed.names.add('plum')) && throws<UnsupportedError>(() => echoed.counts['plum'] = 1), 'Received sets and maps cannot change');

      final merged = keeper.merge({1, 2, 3}, {3, 4, -5});
      check(merged.length == 5 && merged.containsAll([1, 2, 3, 4, -5]), 'C++ merges two sets');
      check(keeper.merge({}, {}).isEmpty, 'Empty sets round-trip');

      final inverted = keeper.invert({'a': 1, 'b': 2, 'c': 1});
      check(inverted.length == 2 && inverted[1]!.length == 2 && inverted[1]!.containsAll(['a', 'c']) && inverted[2]!.single == 'b', 'C++ returns a map of sets');

      final counts = keeper.countWith(DartCounter(), ['x', 'y', 'x', 'x']);
      check(counts.length == 2 && counts['x'] == 3 && counts['y'] == 1, 'C++ calls a Dart counter that returns a map');
      final kept = keeper.keepWith(DartCounter(), {Color.Red, Color.Blue, Color.Green});
      check(kept.length == 2 && kept.contains(Color.Red) && kept.contains(Color.Green), 'C++ passes a set to a Dart implementation and receives its set');

      check(keeper.findById(42) == 'id 42' && keeper.findByName('four') == 4, 'Each overload has its own Dart name');
    } finally {
      keeper.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart sets, maps and overloads passed');
}
