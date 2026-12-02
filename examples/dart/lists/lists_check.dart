import 'dart:io';

import 'package:catalog/catalog.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

bool rejects(void Function() change) {
  try {
    change();
    return false;
  } on UnsupportedError {
    return true;
  }
}

// Counts the availabilities C++ passes, so C++ can prove Dart received the whole list.
final class DartAvailabilitySource implements AvailabilitySource {
  @override
  int count(List<Availability> availabilities) {
    check(availabilities.length == 3 && availabilities[0] == Availability.Pending && availabilities[1] == Availability.Active && availabilities[2] == Availability.Pending, 'Dart receives the availabilities C++ passes');
    return availabilities.length;
  }
}

Future<void> main() async {
  try {
    final catalog = Catalog.create();

    final availabilities = catalog.availabilities([Availability.Pending, Availability.Active]);
    check(availabilities.length == 2 && availabilities[0] == Availability.Active && availabilities[1] == Availability.Pending, 'C++ reverses an enum list');
    check(rejects(() => availabilities.add(Availability.Active)), 'A received enum list cannot change');

    final grants = catalog.grants([Sharing.Read, Sharing.Write | Sharing.Remote]);
    check(grants.length == 2 && grants[0] == (Sharing.Write | Sharing.Remote) && grants[1] == Sharing.Read, 'C++ reverses a flags list and keeps bit 31');

    final selection = catalog.echo(Selection([Availability.Active, Availability.Pending], grants: [Sharing.Remote]));
    check(selection.availabilities.length == 2 && selection.availabilities[1] == Availability.Pending && selection.grants != null && selection.grants!.single == Sharing.Remote, 'A record carries enum and flags lists');
    check(catalog.echo(Selection([])).availabilities.isEmpty && catalog.echo(Selection([])).grants == null, 'An empty list and an absent optional list round-trip');

    try {
      catalog.unknownAvailability();
      throw StateError('An undeclared enum value must not reach Dart');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.invalidArgument || error.status == PolyGlueStatus.invalidDescriptor, 'An undeclared enum value fails with a typed status');
    }

    check(catalog.forward(DartAvailabilitySource()) == 3, 'C++ passes an enum list to a Dart implementation');
    check(catalog.reject(DartAvailabilitySource()) == -PolyGlueStatus.invalidArgument.code, 'C++ cannot pass an undeclared enum value to Dart');
  } finally {
    await PolyGlue.close();
  }

  stdout.writeln('Dart enum and flags lists passed');
}
