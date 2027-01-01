import 'package:pairs_host/native_host.dart';

/// Runs every ordered pair and writes the passed cases to the file named by the argument.
Future<void> main(List<String> arguments) async => print(await NativeHost.runDart(arguments.single));
