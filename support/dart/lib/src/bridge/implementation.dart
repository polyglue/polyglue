import '../codecs/interface_codec.dart';
import '../polyglue_error.dart';
import '../polyglue_error_details.dart';
import '../polyglue_status.dart';
import 'bridge.dart';
import 'failure.dart';

/// Builds a class the IDL names at the first call that reaches it, on the isolate that offered it. A failed construction is not retried, as in every other language.
final class Implementation<T extends Object> {
  Implementation(this._codec, this._service, this._name, this._create);

  final InterfaceCodec<T> _codec;
  final String _service;
  final String _name;
  final T Function() _create;
  T? _created;
  String? _failure;
  bool _creating = false;

  /// Offers the class to native code, which builds it when the service slot is empty.
  void offer(Bridge bridge) => bridge.host.offerService(_service, _codec.name, _codec.host(() => _instance));

  T get _instance {
    if (_created case final created?) {
      return created;
    }

    if (_failure case final failure?) {
      throw _refuse(PolyGlueStatus.missingService, '$failure. A failed creation is not retried, so set the service in its slot, or fix the implementation and restart the app');
    }

    if (_creating) {
      throw _refuse(PolyGlueStatus.reentrantWait, 'Creating the Dart class $_name named for $_service called $_service again before the creation finished. Do not call a service from the constructor of its own implementation');
    }

    _creating = true;

    try {
      return _created = _create();
    } catch (error) {
      final failure = _failure = 'Creating $_name for $_service failed: ${Failure.message(error)}';
      throw error is PolyGlueError ? error : _refuse(PolyGlueStatus.providerFailed, failure);
    } finally {
      _creating = false;
    }
  }

  static PolyGlueError _refuse(PolyGlueStatus status, String message) => PolyGlueError(status, PolyGlueErrorDetails('', 'create', message));
}
