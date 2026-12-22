import 'package:geo/geo.dart';
import 'package:maps/geo_checks.dart';

Future<void> main() async {
  await verifyGeo();
  print('Dart external types passed');

  // Detaching the isolate releases the trackers native code still holds, so the program ends.
  await PolyGlue.close();
}
