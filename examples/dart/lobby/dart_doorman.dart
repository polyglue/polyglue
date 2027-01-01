import 'package:lobby/lobby.dart';

/// Takes the post of the C++ doorman.
final class DartDoorman implements Doorman {
  @override
  String greet(String visitor) => 'Hello, $visitor';
}
