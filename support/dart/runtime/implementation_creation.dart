part of 'dart_bridge.dart';

// Builds the class the IDL names on the isolate that offered it, at the first call that reaches it. A failed construction is reported once with its cause and is not retried, as in every other language.
final class _ImplementationCreation<T extends Object> {
  _ImplementationCreation(this._service, this._name, this._create);

  final String _service;
  final String _name;
  final T Function() _create;
  T? _created;
  String? _failure;
  bool _creating = false;

  /// The instance once it was created, or null before.
  T? get created => _created;

  T get instance {
    final created = _created;

    if (created != null) {
      return created;
    }

    final failure = _failure;

    if (failure != null) {
      throw PolyGlueError(PolyGlueStatus.missingService, PolyGlueErrorDetails('', 'create', '$failure. A failed creation is not retried, so set the service in its slot, or fix the implementation and restart the app'));
    }

    if (_creating) {
      throw PolyGlueError(PolyGlueStatus.reentrantWait, PolyGlueErrorDetails('', 'create', 'Creating the Dart class $_name named for $_service called $_service again before the creation finished. Do not call a service from the constructor of its own implementation'));
    }

    _creating = true;

    try {
      return _created = _create();
    } on PolyGlueError catch (error) {
      _failure = _message(error);
      rethrow;
    } catch (error) {
      final message = _message(error);
      _failure = message;
      throw PolyGlueError(PolyGlueStatus.providerFailed, PolyGlueErrorDetails('', 'create', message));
    } finally {
      _creating = false;
    }
  }

  String _message(Object error) => 'Creating $_name for $_service failed: ${failureMessage(error)}';
}
