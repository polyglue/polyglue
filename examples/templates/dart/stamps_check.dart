import 'package:polyglue_generated_stamps/polyglue_generated_stamps.dart';

void main() {
  final point = Point(3, -4);

  if (stampsRecordCount != 1 || point.x + point.y != -1) {
    throw StateError('The custom Dart template output is wrong');
  }

  print('Dart custom template passed');
}
