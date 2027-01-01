import 'package:courier/courier.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<PolyGlueStatus?> failure(Future<Object?> Function() call) async {
  try {
    await call();
    return null;
  } on PolyGlueError catch (error) {
    return error.status;
  }
}

// A Dart warehouse whose async methods finish later on the event loop, so C++ waits for them after its own call has returned.
final class DartWarehouse implements Warehouse {
  int calls = 0;
  bool exhausted = false;

  @override
  Future<Parcel> fetch(String name) async {
    calls++;
    await Future<void>.delayed(Duration.zero);

    if (name == 'lost') {
      throw const PolyGlueError(PolyGlueStatus.invalidArgument);
    }

    if (name == 'broken') {
      throw StateError('The warehouse is broken');
    }

    return Parcel(name, name.length);
  }

  @override
  Future<int> weigh(Parcel parcel) async => parcel.weight + parcel.label.length;

  @override
  Future<void> rest() => Future<void>.delayed(const Duration(milliseconds: 1));

  @override
  int count() => exhausted ? throw OutOfMemoryError() : calls;
}

// A Dart sorter that calls the C++ lambdas it receives, which are valid only during each call.
final class DartSorter implements Sorter {
  @override
  int sort(int count, Progress progress) {
    var done = 0;

    while (done < count && progress(done + 1, count)) {
      done++;
    }

    return done;
  }

  @override
  String name(Label label, String text) => label(text);
}

void checkCallbacks() {
  final packer = Packer.create();

  var seen = 0;
  check(packer.pack(5, (done, total) => ++seen < 3 && done <= total) == 2 && seen == 3, 'C++ calls a scoped Dart function during the call');
  check(packer.pack(3, (done, total) => packer.pack(2, (inner, count) => true) == 2) == 3, 'A Dart function calls C++ again with a function of its own');
  packer.keep((done, total) => done == 7 && total == 7);
  check(packer.fire(7), 'C++ keeps a retained Dart function and calls it during a later call');
  packer.forget();
  packer.escape((done, total) => true);
  check(packer.stale() == PolyGlueStatus.staleHandle.code, 'A scoped Dart function C++ keeps past its call is stale');
  check(packer.check(DartSorter()) == 'ok', 'A Dart implementation calls the scoped C++ lambdas it receives');
}

// create() opens a new C++ courier each time, and shared() always returns the one shared courier, whose async operations Dart awaits.
Future<void> checkFactories() async {
  final shared = Courier.shared();
  final opened = Courier.opened();
  check(await Courier.shared().measure('ab', 5) == 7, 'The shared courier answers an async call');
  check(Courier.opened() == opened, 'shared() returns the courier it already opened');

  final created = Courier.create();
  check(Courier.opened() == opened + 1, 'create() opens a new courier');
  check(await created.measure('abc', 1) == 4, 'A created courier answers an async call');
  check(await shared.measure('a', 2) == 3, 'The first shared reference still works');
}

Future<void> main() async {
  try {
    final warehouse = DartWarehouse();
    ServiceRegistry.set(warehouseService, warehouse);
    final courier = Courier.shared();

    final parcel = await courier.deliver('box');
    check(parcel.label == 'box' && parcel.weight == 6, 'C++ completes with the parcel the Dart warehouse returned later');
    check(await courier.measure('ab', 5) == 7, 'C++ passes a record to a Dart async method and receives its result');
    check(await courier.pause() == 1, 'C++ calls a synchronous Dart method during the call and then waits for an async one');
    check(await failure(() => courier.deliver('lost')) == PolyGlueStatus.invalidArgument, 'A status a Dart async method reports reaches the caller');
    check(await failure(() => courier.deliver('broken')) == PolyGlueStatus.providerFailed, 'Any other Dart error is a provider failure');

    warehouse.exhausted = true;
    check(await failure(courier.pause) == PolyGlueStatus.resourceExhausted, 'A synchronous Dart method that runs out of memory reports it');
    warehouse.exhausted = false;

    final names = [for (var index = 0; index < 32; ++index) 'item$index'];
    final parcels = await Future.wait([for (final name in names) courier.deliver(name)]);
    check(parcels.map((item) => item.label).join(',') == names.join(','), 'Many operations queued at once each complete');
    check(parcels.every((item) => item.weight == item.label.length * 2), 'Every queued operation keeps its own arguments');

    await checkFactories();
    checkCallbacks();
    print('Dart async providers and callbacks passed');
  } finally {
    await PolyGlue.close();
  }
}
