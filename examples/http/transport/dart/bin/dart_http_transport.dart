import 'dart:io' as io;
import 'dart:typed_data';

import 'package:transport/transport.dart';

/// The Dart HttpTransport. HttpClient runs on the isolate's event loop, so a fetch never blocks the isolate.
final class DartHttpTransport implements HttpTransport {
  final io.HttpClient _client = io.HttpClient()..connectionTimeout = const Duration(seconds: 5);

  @override
  Future<HttpReply> fetch(HttpRequest input, Uint8List? body) async {
    final request = await _client.openUrl(input.method, Uri.parse(input.url));

    for (final field in input.headers) {
      request.headers.add(field.name, field.value);
    }

    if (body != null) {
      request.contentLength = body.length;
      request.add(body);
    }

    final response = await request.close();
    final data = BytesBuilder(copy: false);
    await response.forEach(data.add);
    final headers = <HttpHeader>[];
    response.headers.forEach((name, values) => headers.addAll(values.map((value) => HttpHeader(name, value))));
    return HttpReply(response.statusCode, headers, data.takeBytes());
  }

  /// Closes the client's idle connections once the check is done.
  void close() => _client.close();
}
