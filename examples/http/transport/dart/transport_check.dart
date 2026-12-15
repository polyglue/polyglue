import 'package:transport/transport.dart';

import 'dart_http_transport.dart';

// C++ drives the fixture cases through the Dart transport in the service slot. Each fetch completes on this isolate's event loop, which the C++ check never blocks.
Future<void> main(List<String> arguments) async {
  if (arguments.length != 1) {
    throw ArgumentError('usage: transport_check <fixture port>');
  }

  final transport = DartHttpTransport();

  try {
    ServiceRegistry.set<HttpTransport>(transport);
    final cases = await TransportFixture.verify(int.parse(arguments[0]));
    ServiceRegistry.clear<HttpTransport>();
    print('Dart HTTP transport passed: $cases');
  } finally {
    transport.close();
    await PolyGlue.close();
  }
}
