import 'dart:typed_data';

import 'package:festival/festival.dart' as festival;
import 'package:festival/festival.dart' show Festival, PolyGlue;
import 'package:polyglue_support/polyglue_support.dart' show PolyGlueError, PolyGlueStatus;

import 'dart_screen.dart';

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

// The types of the festival share their names with types of Dart and of the support package, so the app reads the festival through a prefix.
Future<void> main() async {
  try {
    final plans = Festival.create();
    final opening = festival.Set('Tide', ['Wave', 'Foam'], {'Wave': 4, 'Foam': 5}, {'rock'}, Uint8List.fromList([7]));
    final closing = festival.Set('Moss', ['Fern'], {'Fern': 6}, const {}, Uint8List(0));

    final program = plans.plan([opening, closing]);
    check(program == festival.List([opening, closing], BigInt.from(15)), 'The program differs');

    final site = festival.Map([festival.Type.open, festival.Type.covered], {'Lake': opening});
    check(plans.opener(site, 'Lake') == opening && plans.opener(site, 'Hill') == null, 'The opening sets differ');

    check(plans.next(festival.FuturePlanned(closing)).value == closing, 'The planned set differs');
    check(plans.next(const festival.FutureUnknown()).error == festival.PolyGlueError(404, 'No band is planned'), 'The missing set differs');

    final loaded = await plans.load('Dune');
    check(loaded.band == 'Dune' && loaded.minutes['Intro'] == 3 && loaded.poster.length == 3, 'The loaded set differs');

    check(plans.show(const DartScreen(), opening) == 'Tide: Wave, Foam!', 'C++ must ask the Dart screen');
    checkFailure(plans);
    PolyGlue.release(plans);

    print('Dart shared type names passed');
  } finally {
    await PolyGlue.close();
  }
}

void checkFailure(Festival plans) {
  try {
    plans.cancel();
  } on PolyGlueError catch (error) {
    check(error.status == PolyGlueStatus.providerFailed && error.details!.message.contains('cannot be canceled'), 'The failure differs: $error');
    return;
  }

  throw StateError('A canceled festival must fail');
}
