import 'package:pairs_host/web_host.dart';

/// Hands the Flutter host to the page, which runs the pairs.
Future<void> runPairs() => WebHost.offer('flutter');
