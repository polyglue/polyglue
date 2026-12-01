import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_catalog/polyglue_generated_catalog.dart';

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

// Counts the modes C++ passes, so C++ can prove Dart received the whole list.
final class DartModeSource implements ModeSource {
  @override
  int count(List<Mode> modes) {
    check(modes.length == 3 && modes[0] == Mode.Pending && modes[1] == Mode.Active && modes[2] == Mode.Pending, 'Dart receives the modes C++ passes');
    return modes.length;
  }
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bindings = NativeBindings.attach(library);

  try {
    final catalog = Catalog.create();

    try {
      final modes = catalog.modes([Mode.Pending, Mode.Active]);
      check(modes.length == 2 && modes[0] == Mode.Active && modes[1] == Mode.Pending, 'C++ reverses an enum list');
      check(rejects(() => modes.add(Mode.Active)), 'A received enum list cannot change');

      final grants = catalog.grants([Access.Read, Access.Write | Access.Remote]);
      check(grants.length == 2 && grants[0] == (Access.Write | Access.Remote) && grants[1] == Access.Read, 'C++ reverses a flags list and keeps bit 31');

      final selection = catalog.echo(Selection([Mode.Active, Mode.Pending], grants: [Access.Remote]));
      check(selection.modes.length == 2 && selection.modes[1] == Mode.Pending && selection.grants != null && selection.grants!.single == Access.Remote, 'A record carries enum and flags lists');
      check(catalog.echo(Selection([])).modes.isEmpty && catalog.echo(Selection([])).grants == null, 'An empty list and an absent optional list round-trip');

      try {
        catalog.unknownMode();
        throw StateError('An undeclared enum value must not reach Dart');
      } on PolyGlueError catch (error) {
        check(error.status == PolyGlueStatus.invalidArgument || error.status == PolyGlueStatus.invalidDescriptor, 'An undeclared enum value fails with a typed status');
      }

      check(catalog.forward(DartModeSource()) == 3, 'C++ passes an enum list to a Dart implementation');
      check(catalog.reject(DartModeSource()) == -PolyGlueStatus.invalidArgument.code, 'C++ cannot pass an undeclared enum value to Dart');
    } finally {
      catalog.close();
    }

    await bindings.drainCallbacks();
  } finally {
    bindings.close();
  }

  stdout.writeln('Dart enum and flags lists passed');
}
