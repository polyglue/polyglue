import 'dart:typed_data';

import 'package:transport/transport.dart';

import 'dart_http_transport.dart';

// C++ drives the fixture cases through the Dart transport in the service slot. Each fetch completes on this isolate's event loop, which the C++ check never blocks.
Future<void> main(List<String> arguments) async {
  if (arguments.length != 1) {
    throw ArgumentError('usage: transport_check <fixture port>');
  }

  final transport = DartHttpTransport();

  try {
    ServiceRegistry.set(httpTransportService, transport);
    final port = int.parse(arguments[0]);
    final cases = await TransportFixture.verify(port);

    // The call copies its arguments before it returns, so a later change of the list never reaches the transport.
    final body = Uint8List.fromList([1, 2, 3]);
    final echoed = ServiceRegistry.get(httpTransportService).fetch(HttpRequest('http://127.0.0.1:$port/echo', 'POST', []), body);
    body.fillRange(0, 3, 9);

    if ((await echoed).body.join(',') != '1,2,3') {
      throw StateError('Dart changed the body of a fetch that already started');
    }

    // The C++ transport that takes the slot answers while a Dart fetch is in flight, and the fetch still ends with its reply.
    await TransportFixture.replaceDuringFetch(port);
    final replaced = await TransportFixture.fetchText('replacement');
    await transport.fetch(HttpRequest('http://127.0.0.1:$port/release', 'GET', []), null);
    final held = await TransportFixture.finishFetch();

    if (replaced != 'replacement' || held != 'held') {
      throw StateError('Dart transport replacement failed: $replaced, $held');
    }

    print('Dart HTTP transport passed: $cases');
  } finally {
    transport.close();
    await PolyGlue.close();
  }
}
