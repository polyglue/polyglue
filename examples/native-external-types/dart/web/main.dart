import 'package:geo/geo.dart';
import 'package:maps/geo_checks.dart';

Future<void> main() async {
  await PolyGlue.load();

  // The browser reports an uncaught Dart error without its message, so the page prints it first.
  try {
    await verifyGeo();
  } catch (error) {
    print('Dart Web external types failed: $error');
    rethrow;
  }

  print('Dart Web external types passed');
}
