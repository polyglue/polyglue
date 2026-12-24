import 'dart:async';
import 'dart:convert';
import 'dart:ffi';
import 'dart:math';
import 'dart:typed_data';

import 'dart_attachment.dart';
import 'failure_message.dart';
import 'polyglue_byte_values.dart';
import 'polyglue_bytes_view.dart';
import 'polyglue_error.dart';
import 'polyglue_token.dart';
import 'polyglue_transfer.dart';
import 'record_list_codec.dart';
import 'scalar_arrays.dart';
import 'text_values.dart';
import 'value_lists.dart';

part 'async_calls.dart';
part 'async_jobs.dart';
part 'callback_root.dart';
part 'dart_byte_values.dart';
part 'implementation_creation.dart';
part 'isolate_anchor.dart';
part 'native_reference.dart';
part 'open_reference.dart';
part 'open_references.dart';
part 'provider_owner.dart';
part 'stream_calls.dart';
part 'stream_producer.dart';
part 'value_reader.dart';

typedef _InvokeNative = Uint32 Function(Uint32, Uint32, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _CallNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _CallDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _StaticNative = Uint32 Function(Pointer<DartAttachment>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _StaticDart = int Function(Pointer<DartAttachment>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _BindNative = Uint32 Function(Pointer<DartAttachment>, Uint32, Pointer<PolyGlueToken>);
typedef _BindDart = int Function(Pointer<DartAttachment>, int, Pointer<PolyGlueToken>);
typedef _Exchange = int Function(Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Uint64>, Pointer<PolyGlueByteValues>, Pointer<Pointer<Void>>);
typedef _DiscardNative = Void Function(Pointer<DartAttachment>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _DiscardDart = void Function(Pointer<DartAttachment>, Pointer<Uint64>, Pointer<PolyGlueByteValues>);
typedef _DetailsReadNative = Uint32 Function(Pointer<Void>, Uint32, Pointer<PolyGlueBytesView>);
typedef _DetailsReadDart = int Function(Pointer<Void>, int, Pointer<PolyGlueBytesView>);
typedef _DetailsReportNative = Void Function(Pointer<Pointer<Void>>, Uint32, Pointer<Uint8>, Uint64, Pointer<Uint8>, Uint64, Pointer<Uint8>, Uint64);
typedef _DetailsReportDart = void Function(Pointer<Pointer<Void>>, int, Pointer<Uint8>, int, Pointer<Uint8>, int, Pointer<Uint8>, int);
typedef _NotifyNative = Void Function(Uint32);
typedef _AttachNative = Uint32 Function(Pointer<Void>, Pointer<NativeFunction<_InvokeNative>>, Pointer<NativeFunction<_NotifyNative>>, Pointer<Pointer<DartAttachment>>);
typedef _AttachDart = int Function(Pointer<Void>, Pointer<NativeFunction<_InvokeNative>>, Pointer<NativeFunction<_NotifyNative>>, Pointer<Pointer<DartAttachment>>);
typedef DartDispatch = void Function(int, Pointer<Uint64>, DartByteValues, Pointer<Uint64>, DartByteValues);

final class DartBridge {
  // The isolate attaches once to the app binary, and every module of the app checks its contracts through the same attachment.
  DartBridge(DynamicLibrary library) : _library = library {
    final abi = library.lookupFunction<Uint32 Function(), int Function()>('polyglue_dart_abi');
    if (abi() != 12) {
      throw const PolyGlueError(PolyGlueStatus.incompatibleAbi);
    }

    final tokenSize = library.lookupFunction<Size Function(), int Function()>('polyglue_dart_token_size');
    _tokenSize = tokenSize();
    if (_tokenSize != _tokenWords * 8) {
      throw const PolyGlueError(PolyGlueStatus.incompatibleAbi);
    }

    _allocate = library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate');
    _free = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free');
    _createValues = library.lookupFunction<Pointer<PolyGlueByteValues> Function(Uint32), Pointer<PolyGlueByteValues> Function(int)>('polyglue_dart_values_create');
    _releaseValues = library.lookupFunction<Void Function(Pointer<PolyGlueByteValues>), void Function(Pointer<PolyGlueByteValues>)>('polyglue_dart_values_release');
    _allocateValue = library.lookupFunction<Uint32 Function(Pointer<PolyGlueByteValues>, Uint32, Uint64, Pointer<PolyGlueBytesView>), int Function(Pointer<PolyGlueByteValues>, int, int, Pointer<PolyGlueBytesView>)>('polyglue_dart_values_allocate');
    _readValue = library.lookupFunction<Uint32 Function(Pointer<PolyGlueByteValues>, Uint32, Pointer<PolyGlueBytesView>), int Function(Pointer<PolyGlueByteValues>, int, Pointer<PolyGlueBytesView>)>('polyglue_dart_values_read');
    _release = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>)>('polyglue_dart_provider_release');
    final finalize = library.lookup<NativeFunction<Void Function(Pointer<Void>)>>('polyglue_dart_owner_finalize');
    _finalizer = _finalizers.putIfAbsent(finalize.address, () => NativeFinalizer(finalize));
    _retain = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_dart_provider_retain');
    _detach = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint64), int Function(Pointer<DartAttachment>, int)>('polyglue_dart_detach');
    _hold = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>)>('polyglue_dart_hold');
    _closeServices = library.lookupFunction<Uint32 Function(Pointer<DartAttachment>), int Function(Pointer<DartAttachment>)>('polyglue_dart_close_services');
    _closeObservation = library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>)>('polyglue_dart_service_observation_close');
    _readDetails = library.lookupFunction<_DetailsReadNative, _DetailsReadDart>('polyglue_dart_error_details_read');
    _destroyDetails = library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_error_details_destroy');
    _reportDetails = library.lookupFunction<_DetailsReportNative, _DetailsReportDart>('polyglue_dart_error_details_report');
    final attach = library.lookupFunction<_AttachNative, _AttachDart>('polyglue_dart_attach');

    final invoke = NativeCallable<_InvokeNative>.isolateLocal(_dispatch, exceptionalReturn: 13);
    try {
      final notify = NativeCallable<_NotifyNative>.listener(_onReleased);
      try {
        final attachment = _attach(attach, invoke, notify);
        _attachment = attachment;
        _invoke = invoke;
        _notify = notify;
        final end = library.lookup<NativeFunction<Void Function(Pointer<Void>)>>('polyglue_dart_isolate_end');
        _isolateEnd = _finalizers.putIfAbsent(end.address, () => NativeFinalizer(end));
        _anchors.add(_anchor);
        _isolateEnd.attach(_anchor, attachment.cast(), detach: _anchor);
      } catch (_) {
        notify.close();
        rethrow;
      }
    } catch (_) {
      invoke.close();
      rethrow;
    }
  }

  // The Dart VM gives native code its function table, so the attachment asks the VM which isolate a thread runs.
  Pointer<DartAttachment> _attach(_AttachDart attach, NativeCallable<_InvokeNative> invoke, NativeCallable<_NotifyNative> notify) {
    final output = _allocateBytes(sizeOf<Pointer<Void>>()).cast<Pointer<DartAttachment>>();

    try {
      PolyGlueError.check(attach(NativeApi.initializeApiDLData, invoke.nativeFunction, notify.nativeFunction, output));
      return output.value;
    } finally {
      _free(output.cast());
    }
  }

  // A reference crosses as the four words of its owner token.
  static const _tokenWords = 4;

  // The longest time in milliseconds that closing waits for native threads that are leaving their last release.
  static const _detachLimit = 10000;

  // A native finalizer runs only while it is reachable itself, so the isolate keeps one per library for as long as it lives, even after every bridge and reference is gone.
  static final _finalizers = <int, NativeFinalizer>{};

  // An isolate that ends without close still holds its slots, so a finalizer on an object the isolate keeps until it ends closes the attachment when its isolate group shuts down.
  static final _anchors = <_IsolateAnchor>{};

  final DynamicLibrary _library;
  final _verified = <String>{};
  final _roots = <int, _CallbackRoot>{};
  final _operations = <int, void Function()>{};
  final _observers = <int, StreamController<void>>{};

  // The native streams this isolate reads, and the ones its implementations produce by the key that tells of a reader that left. Closing ends both.
  final _pumps = <_StreamPump<Object?>>{};
  final _feeds = <int, _StreamFeed<Object?>>{};
  final _openReferences = _OpenReferences();
  final _observations = <int, Pointer<PolyGlueToken>>{};
  late final _watch = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Uint32), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, int)>('polyglue_dart_async_watch');
  late final _releaseOperation = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>)>('polyglue_dart_async_release');
  late final _subscribeStream = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_dart_stream_subscribe');
  late final _requestStream = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Uint64), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, int)>('polyglue_dart_stream_request');
  late final _watchStream = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Uint32), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, int)>('polyglue_dart_stream_watch');
  late final _cancelStream = _library.lookupFunction<_StreamTicketNative, _StreamTicketDart>('polyglue_dart_stream_cancel');
  late final _releaseStream = _library.lookupFunction<_StreamTicketNative, _StreamTicketDart>('polyglue_dart_stream_release');
  late final _createStream = _library.lookupFunction<_StreamCreateNative, _StreamCreateDart>('polyglue_dart_stream_create');
  late final _watchProducer = _library.lookupFunction<Uint32 Function(Pointer<_StreamProducer>, Uint32), int Function(Pointer<_StreamProducer>, int)>('polyglue_dart_stream_producer_watch');
  late final _weaken = _library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>)>('polyglue_dart_weak_weaken');
  late final _upgrade = _library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>, Pointer<Uint32>), int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>, Pointer<Uint32>)>('polyglue_dart_weak_upgrade');
  late final _finishStream = _library.lookupFunction<_StreamFinishNative, _StreamFinishDart>('polyglue_dart_stream_finish');

  // Releases a stream source the collector dropped before anything listened to it, or a subscription its isolate left open when it ended, which stops the producer.
  late final NativeFinalizer _streamFinalizer = _nativeFinalizer('polyglue_dart_stream_finalize');
  late final _nextJob = _library.lookupFunction<_JobNextNative, _JobNextDart>('polyglue_dart_job_next');
  late final _finishJob = _library.lookupFunction<_JobFinishNative, _JobFinishDart>('polyglue_dart_job_finish');
  late final int _tokenSize;
  late final Pointer<DartAttachment> _attachment;
  late final NativeCallable<_InvokeNative> _invoke;
  late final NativeCallable<_NotifyNative> _notify;
  late final Pointer<Void> Function(int) _allocate;
  late final void Function(Pointer<Void>) _free;
  late final Pointer<PolyGlueByteValues> Function(int) _createValues;
  late final void Function(Pointer<PolyGlueByteValues>) _releaseValues;
  late final int Function(Pointer<PolyGlueByteValues>, int, int, Pointer<PolyGlueBytesView>) _allocateValue;
  late final int Function(Pointer<PolyGlueByteValues>, int, Pointer<PolyGlueBytesView>) _readValue;
  late final int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>) _release;
  // Releases a reference the collector dropped before it was released, so an application never has to release one itself.
  late final NativeFinalizer _finalizer;
  late final NativeFinalizer _isolateEnd;
  final _anchor = _IsolateAnchor();
  late final int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>) _retain;
  late final int Function(Pointer<DartAttachment>, int) _detach;
  late final int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>) _hold;
  late final int Function(Pointer<DartAttachment>) _closeServices;
  late final int Function(Pointer<PolyGlueToken>) _closeObservation;
  late final _DetailsReadDart _readDetails;
  late final void Function(Pointer<Void>) _destroyDetails;
  late final _DetailsReportDart _reportDetails;
  int _nextKey = 1;
  int _jobs = 0;
  bool _closed = false;

  /// The app binary this bridge attached to.
  DynamicLibrary get library => _library;

  /// The attachment of this isolate. Native code that calls a Dart service receives it and marks the call with `polyglue::dart::Entry`.
  Pointer<DartAttachment> get attachment {
    _ensureOpen();
    return _attachment;
  }

  /// The attachment a release passes, which marks the call for native code that calls Dart from a destructor. A reference can outlive the attachment, and its release then passes none.
  Pointer<DartAttachment> get releasing => _closed ? nullptr : _attachment;

  /// Checks that the app binary was compiled from the same IDL as a module's glue. Every module checks its own contract entry, and an importing module also checks each module it imports.
  void require(Map<String, List<int>> contracts) {
    _ensureOpen();

    for (final MapEntry(key: entry, value: contract) in contracts.entries) {
      if (_verified.contains(entry)) {
        continue;
      }

      final int Function(int, int, int, int) verify;

      try {
        verify = _library.lookupFunction<Uint32 Function(Uint64, Uint64, Uint64, Uint64), int Function(int, int, int, int)>(entry);
      } on ArgumentError {
        throw PolyGlueError(PolyGlueStatus.incompatibleContract, PolyGlueErrorDetails(entry, 'load', 'The app binary was not compiled with the glue of this module'));
      }

      PolyGlueError.check(verify(contract[0], contract[1], contract[2], contract[3]));
      _verified.add(entry);
    }
  }

  R invoke<R>(ProviderOwner owner, String symbol, int inputWidth, bool hasInputValues, int resultWidth, bool hasResultValues, void Function(Pointer<Uint64>, DartByteValues) encode, R Function(Pointer<Uint64>, DartByteValues) decode, [String? discard]) {
    _checkOwner(owner);
    final call = _library.lookupFunction<_CallNative, _CallDart>(symbol);

    return owner._borrow((attachment, token) => _exchange(inputWidth, hasInputValues, resultWidth, hasResultValues, encode, decode, discard, (words, input, result, output, details) => call(attachment, token, words, input, result, output, details)));
  }

  R invokeStatic<R>(String symbol, int inputWidth, bool hasInputValues, int resultWidth, bool hasResultValues, void Function(Pointer<Uint64>, DartByteValues) encode, R Function(Pointer<Uint64>, DartByteValues) decode, [String? discard]) {
    _ensureOpen();
    final call = _library.lookupFunction<_StaticNative, _StaticDart>(symbol);

    return _exchange(inputWidth, hasInputValues, resultWidth, hasResultValues, encode, decode, discard, (words, input, result, output, details) => call(_attachment, words, input, result, output, details));
  }

  /// Tells whether the provider of a received reference advertises a derived interface, which the generated entry checks through the interface's contract.
  bool supports(ProviderOwner owner, String symbol) {
    _checkOwner(owner);
    final check = _library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>)>(symbol);
    final status = owner._borrow((_, token) => check(token));

    if (status == PolyGlueStatus.incompatibleContract.code) {
      return false;
    }

    PolyGlueError.check(status);
    return true;
  }

  /// Returns the Dart implementation a received reference names when it is one this isolate bound, or null for any other implementation.
  Object? implementationOf(ProviderOwner owner, String symbol) {
    _checkOwner(owner);
    final own = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint32>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>, Pointer<Uint32>)>(symbol);
    final key = _allocateBytes(sizeOf<Uint32>()).cast<Uint32>();

    try {
      PolyGlueError.check(owner._borrow((_, token) => own(_attachment, token, key)));
      final target = _roots[key.value]?.target;
      return target is _ImplementationCreation ? target.created : target;
    } finally {
      _free(key.cast());
    }
  }

  /// Binds a Dart implementation that native code receives as an argument or a service slot stores, with the start of its async operations when it has any. The caller releases the returned owner.
  ProviderOwner bindProvider(String symbol, Object target, DartDispatch dispatch, [DartStart? start]) {
    _ensureOpen();
    final bind = _library.lookupFunction<_BindNative, _BindDart>(symbol);
    final key = _allocateKey();
    _roots[key] = _CallbackRoot(dispatch, start, target);

    try {
      return _own(_newToken((output) => bind(_attachment, key, output)));
    } catch (_) {
      _roots.remove(key)?.released.complete();
      rethrow;
    }
  }

  /// Writes the token of an owner into the words of a call. The owner stays open until the call returns.
  void lendOwner(ProviderOwner owner, Pointer<Uint64> words) {
    _checkOwner(owner);
    owner._borrow((_, token) {
      final source = token.cast<Uint64>();

      for (var index = 0; index < _tokenWords; ++index) {
        words[index] = source[index];
      }
    });
  }

  /// Retains the owner token that native code lends to a Dart implementation for one call, so the implementation may keep it until it or the collector releases it.
  ProviderOwner retainOwner(Pointer<Uint64> words) {
    _ensureOpen();
    return _keep(_newToken((output) => _retain(words.cast<PolyGlueToken>(), output)));
  }

  /// Retains a new owner token for the reference another owner holds, so a Dart implementation hands native code its own token and keeps using the reference.
  ProviderOwner retainCopy(ProviderOwner owner) {
    _checkOwner(owner);
    return owner._borrow((_, token) => _own(_newToken((output) => _retain(token, output))));
  }

  /// Retains a new owner token for another view of a reference Dart keeps, such as a cast to a derived interface.
  ProviderOwner viewOwner(ProviderOwner owner) {
    _checkOwner(owner);
    return owner._borrow((_, token) => _keep(_newToken((output) => _retain(token, output))));
  }

  /// Marks a ticket Dart keeps as held by this isolate and returns the status, so a call through it fails once the isolate closes. Generated code reaches it through PolyGlueWeakRef.
  int hold(Pointer<PolyGlueToken> ticket) {
    _ensureOpen();
    return _hold(_attachment, ticket);
  }

  /// Writes a new owner token into [owner] while the implementation of [weak] lives, sets [present] and returns the status. Generated code reaches it through PolyGlueWeakRef.
  int upgrade(Pointer<PolyGlueToken> weak, Pointer<PolyGlueToken> owner, Pointer<Uint32> present) {
    _ensureOpen();
    return _upgrade(weak, owner, present);
  }

  /// Writes the token of an owner into the result words of a Dart implementation. The returned transfer hands the owner to native code, which releases it after delivering the result, or releases it here when the result fails.
  PolyGlueTransfer transferOwner(ProviderOwner owner, Pointer<Uint64> words) {
    lendOwner(owner, words);
    return PolyGlueTransfer(() => _free(owner._detach().cast()), owner.release);
  }

  /// Writes a weak ticket for the implementation an owner holds into [weak], which never keeps that implementation alive, and returns the status. Generated code reaches it through PolyGlueWeakRef.
  int weaken(ProviderOwner owner, Pointer<PolyGlueToken> weak) {
    _checkOwner(owner);
    return owner._borrow((_, token) => _weaken(token, weak));
  }

  /// Takes over the owner token that a native call wrote into its result words, and clears those words, so native code releases only the owners Dart never took over.
  ProviderOwner adoptOwner(Pointer<Uint64> words) {
    _ensureOpen();
    final token = _copyToken(words);

    for (var index = 0; index < _tokenWords; ++index) {
      words[index] = 0;
    }

    return _keep(token);
  }

  /// Borrows the scoped callback lease that native code lends to a Dart implementation for one call. Native code revokes the lease when the call returns, so releasing the owner only forgets it.
  ProviderOwner borrowOwner(Pointer<Uint64> words) {
    _ensureOpen();
    return _keep(_copyToken(words), borrowed: true);
  }

  Pointer<PolyGlueToken> _copyToken(Pointer<Uint64> words) {
    return _newToken((output) {
      final target = output.cast<Uint64>();

      for (var index = 0; index < _tokenWords; ++index) {
        target[index] = words[index];
      }

      return 0;
    });
  }

  R _exchange<R>(int inputWidth, bool hasInputValues, int resultWidth, bool hasResultValues, void Function(Pointer<Uint64>, DartByteValues) encode, R Function(Pointer<Uint64>, DartByteValues) decode, String? discard, _Exchange call) {
    final words = _allocateBytes(8 * (inputWidth + resultWidth + 1)).cast<Uint64>();
    final details = (words + inputWidth + resultWidth).cast<Pointer<Void>>();
    details.value = nullptr;

    try {
      return _withValues(
        hasInputValues ? inputWidth : 0,
        (input) => _withValues(hasResultValues ? resultWidth : 0, (output) {
          final result = words + inputWidth;
          encode(words, input);
          final status = call(words, input._values, result, output._values, details);

          if (status != 0) {
            throw PolyGlueError(PolyGlueStatus.of(status), _adoptDetails(details.value));
          }

          try {
            return decode(result, output);
          } catch (_) {
            // The owners Dart took over cleared their words, so native code releases the ones the failed conversion never reached.
            if (discard != null) {
              _library.lookupFunction<_DiscardNative, _DiscardDart>(discard)(_attachment, result, output._values);
            }

            rethrow;
          }
        }),
      );
    } finally {
      _free(words.cast());
    }
  }

  // Reads and releases the details a failed call published, so the Dart error carries the operation, phase and safe message.
  PolyGlueErrorDetails? _adoptDetails(Pointer<Void> details) {
    if (details == nullptr) {
      return null;
    }

    try {
      return PolyGlueErrorDetails(_detailsText(details, 0), _detailsText(details, 1), _detailsText(details, 2));
    } finally {
      _destroyDetails(details);
    }
  }

  String _detailsText(Pointer<Void> details, int part) {
    final view = _allocateBytes(16).cast<PolyGlueBytesView>();

    try {
      if (_readDetails(details, part, view) != 0 || view.ref.size == 0) {
        return '';
      }

      return utf8.decode(view.ref.data.asTypedList(view.ref.size), allowMalformed: true);
    } finally {
      _free(view.cast());
    }
  }

  // Publishes what a Dart implementation reported for its failure, so the native caller receives the operation, phase and message. Without memory for them the caller still receives the status.
  void _reportFailure(Pointer<Pointer<Void>> details, int status, Object error) {
    if (details == nullptr) {
      return;
    }

    final known = error is PolyGlueError ? error.details : null;
    final operation = known?.operation ?? '';
    final reportedPhase = known?.phase ?? '';
    final phase = reportedPhase.isEmpty ? 'provider' : reportedPhase;
    final message = known?.message ?? failureMessage(error);
    final parts = [utf8.encode(operation), utf8.encode(phase), utf8.encode(message)];
    final size = parts.fold<int>(0, (total, part) => total + part.length);
    final buffer = _allocate(size == 0 ? 1 : size).cast<Uint8>();

    if (buffer == nullptr) {
      return;
    }

    try {
      final bytes = buffer.asTypedList(size == 0 ? 1 : size);
      var offset = 0;

      for (final part in parts) {
        bytes.setAll(offset, part);
        offset += part.length;
      }

      final operationSize = parts[0].length;
      final phaseSize = parts[1].length;
      _reportDetails(details, status, buffer, operationSize, buffer + operationSize, phaseSize, buffer + operationSize + phaseSize, parts[2].length);
    } finally {
      _free(buffer.cast());
    }
  }

  // The details of a failed stream, which its end takes, or null without memory for them.
  Pointer<Void> _describeFailure(int status, Object error) {
    final output = _allocate(sizeOf<Pointer<Void>>()).cast<Pointer<Void>>();

    if (output == nullptr) {
      return nullptr;
    }

    try {
      output.value = nullptr;
      _reportFailure(output, status, error);
      return output.value;
    } finally {
      _free(output.cast());
    }
  }

  R _withValues<R>(int width, R Function(DartByteValues) use) {
    final pointer = width == 0 ? nullptr.cast<PolyGlueByteValues>() : _createValues(width);

    if (width != 0 && pointer == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    try {
      final values = DartByteValues._(this, pointer);

      try {
        return use(values);
      } finally {
        values._close();
      }
    } finally {
      if (pointer != nullptr) {
        _releaseValues(pointer);
      }
    }
  }

  /// Stores a reference that already reaches native code in a service slot. The slot retains its own reference, so the caller keeps and releases its owner as before.
  void putService(String symbol, ProviderOwner owner) {
    _checkOwner(owner);
    final put = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>)>(symbol);
    PolyGlueError.check(owner._borrow(put));
  }

  // Attaches a lazily created implementation through the offer function of its slot, which native code sets the first time it calls the empty slot.
  void _attachOffer(String symbol, _ImplementationCreation creation, DartDispatch dispatch, DartStart? start) {
    _ensureOpen();
    final set = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint32), int Function(Pointer<DartAttachment>, int)>(symbol);
    final key = _allocateKey();
    _roots[key] = _CallbackRoot(dispatch, start, creation);
    final status = set(_attachment, key);

    if (status != 0) {
      _roots.remove(key)?.released.complete();
      throw PolyGlueError(PolyGlueStatus.of(status));
    }
  }

  /// Offers the class the IDL names for [service] when this isolate first uses its module. The class is built here at the first call that reaches it, and native code sets the offered provider the first time it calls the empty slot.
  void offerService<T extends Object>(String symbol, String service, String name, T Function() create, DartDispatch Function(T) dispatch, [DartStart Function(T)? start]) {
    final creation = _ImplementationCreation<T>(service, name, create);
    DartDispatch? invoke;
    DartStart? begin;
    final lazyStart = start == null ? null : (int operation, Pointer<Uint64> input, DartByteValues inputValues, Pointer<Uint64> output, DartByteValues outputValues) => (begin ??= start(creation.instance))(operation, input, inputValues, output, outputValues);
    _attachOffer(symbol, creation, (operation, input, inputValues, output, outputValues) => (invoke ??= dispatch(creation.instance))(operation, input, inputValues, output, outputValues), lazyStart);
  }

  ProviderOwner getService(String symbol) {
    _ensureOpen();
    final get = _library.lookupFunction<Uint32 Function(Pointer<PolyGlueToken>), int Function(Pointer<PolyGlueToken>)>(symbol);
    return _keep(_newToken(get));
  }

  void changeService(String symbol) {
    _ensureOpen();
    final change = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>), int Function(Pointer<DartAttachment>)>(symbol);
    PolyGlueError.check(change(_attachment));
  }

  bool containsService(String symbol) {
    _ensureOpen();
    final contains = _library.lookupFunction<Uint32 Function(Pointer<Uint8>), int Function(Pointer<Uint8>)>(symbol);
    final present = _allocateBytes(1).cast<Uint8>();

    try {
      PolyGlueError.check(contains(present));
      return present.value != 0;
    } finally {
      _free(present.cast());
    }
  }

  Stream<void> observeService(String symbol) {
    final observe = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint32, Pointer<PolyGlueToken>), int Function(Pointer<DartAttachment>, int, Pointer<PolyGlueToken>)>(symbol);
    var key = 0;
    late final StreamController<void> controller;
    controller = StreamController<void>(
      onListen: () {
        try {
          _ensureOpen();
          key = _allocateKey();
          _observations[key] = _newToken((output) => observe(_attachment, key, output));
          _observers[key] = controller;
          controller.add(null);
        } catch (error, stack) {
          controller.addError(error, stack);
          controller.close();
        }
      },
      onCancel: () => _stopObserving(key),
    );
    return controller.stream;
  }

  Future<void> closeServices() async {
    _ensureOpen();
    PolyGlueError.check(_closeServices(_attachment));

    final observers = _observers.values.toList();
    _observers.keys.toList().forEach(_stopObserving);

    // A paused listener receives the end only when it resumes, so closing never waits for it.
    for (final controller in observers) {
      unawaited(controller.close());
    }

    // Nothing may reach a stream once the isolate detached, so both ends of every open stream end here with the reason.
    final retired = [for (final pump in _pumps.toList()) pump.close()];

    for (final feed in _feeds.values.toList()) {
      feed.close();
    }

    await Future.wait(retired);

    // An implementation may close while native code calls it, so the references go after that call returns, when none is borrowed.
    await Future<void>.value();
    _openReferences.release();
    await drainCallbacks();
  }

  void _stopObserving(int key) {
    _observers.remove(key);
    final token = _observations.remove(key);

    if (token == null) {
      return;
    }

    final status = _closeObservation(token);
    _free(token.cast());
    PolyGlueError.check(status);
  }

  Future<void> drainCallbacks() async {
    await Future.wait(_roots.values.map((root) => root.released.future));
  }

  void close() {
    if (_closed) {
      return;
    }

    if (_jobs != 0 || _roots.isNotEmpty || _operations.isNotEmpty || _observers.isNotEmpty || _pumps.isNotEmpty || _feeds.isNotEmpty) {
      throw const PolyGlueError(PolyGlueStatus.drainPending);
    }

    // Dart holds nothing more, so only a native thread that is leaving its last release can still be counted, and it never waits for this isolate.
    PolyGlueError.check(_detach(_attachment, _detachLimit));
    _isolateEnd.detach(_anchor);
    _anchors.remove(_anchor);
    _closed = true;

    _invoke.close();
    _notify.close();
  }

  // An owned token is released by the collector unless release or a transfer detaches it first. A borrowed lease belongs to the native caller, so the exchange forgets it when the call returns.
  ProviderOwner _own(Pointer<PolyGlueToken> token, {bool borrowed = false}) {
    final owner = ProviderOwner._(this, token, borrowed);

    if (!borrowed) {
      _finalizer.attach(owner, token.cast(), detach: owner);
      _openReferences.add(owner);
    }

    return owner;
  }

  // The isolate holds every reference it keeps, so a call through one fails once the isolate closes. An owner that only goes on to native code stays without a holder, and one the isolate cannot hold is released here.
  ProviderOwner _keep(Pointer<PolyGlueToken> token, {bool borrowed = false}) {
    final status = _hold(_attachment, token);

    if (status != 0) {
      if (!borrowed) {
        _release(_attachment, token);
      }

      _free(token.cast());
      throw PolyGlueError(PolyGlueStatus.of(status));
    }

    return _own(token, borrowed: borrowed);
  }

  PolyGlueError _closedStream() => const PolyGlueError(PolyGlueStatus.closedContext, PolyGlueErrorDetails('', 'close', 'PolyGlue closed in Dart while the stream was open'));

  void _ensureOpen() {
    if (_closed) {
      throw const PolyGlueError(PolyGlueStatus.closedContext);
    }
  }

  // A reference can outlive the attachment of its isolate, and a call through it must never reach native code with a detached attachment.
  void _checkOwner(ProviderOwner owner) {
    if (!identical(this, owner._bridge)) {
      throw const PolyGlueError(PolyGlueStatus.invalidOrigin);
    }

    _ensureOpen();
  }

  Pointer<Void> _allocateBytes(int bytes) {
    final memory = _allocate(bytes);
    if (memory == nullptr) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }
    return memory;
  }

  Pointer<PolyGlueToken> _newToken(int Function(Pointer<PolyGlueToken>) create) {
    final token = _allocateBytes(_tokenSize).cast<PolyGlueToken>();
    try {
      PolyGlueError.check(create(token));
      return token;
    } catch (_) {
      _free(token.cast());
      rethrow;
    }
  }

  int _dispatch(int key, int operation, Pointer<Uint64> input, Pointer<PolyGlueByteValues> inputValues, Pointer<Uint64> output, Pointer<PolyGlueByteValues> outputValues, Pointer<Pointer<Void>> details) {
    final root = _roots[key];
    if (root == null) {
      return 4;
    }

    final inputBytes = DartByteValues._(this, inputValues);
    final outputBytes = DartByteValues._(this, outputValues);

    try {
      root.invoke(operation, input, inputBytes, output, outputBytes);
      return 0;
    } on PolyGlueError catch (error) {
      final status = error.providerCode;
      _reportFailure(details, status, error);
      return status;
    } catch (error) {
      _reportFailure(details, PolyGlueStatus.providerFailed.code, error);
      return PolyGlueStatus.providerFailed.code;
    } finally {
      inputBytes._close();
      outputBytes._close();
    }
  }

  // The isolate keeps one native finalizer per finalize function of a library.
  NativeFinalizer _nativeFinalizer(String symbol) {
    final finalize = _library.lookup<NativeFunction<Void Function(Pointer<Void>)>>(symbol);
    return _finalizers.putIfAbsent(finalize.address, () => NativeFinalizer(finalize));
  }

  int _allocateKey() {
    if (_nextKey > 0xffffffff) {
      throw const PolyGlueError(PolyGlueStatus.resourceExhausted);
    }

    return _nextKey++;
  }

  void _onReleased(int key) {
    if (key == 0) {
      _runJobs();
      return;
    }

    final feed = _feeds[key];

    if (feed != null) {
      feed.abandon();
      return;
    }

    final observer = _observers[key];

    if (observer != null) {
      observer.add(null);
      return;
    }

    final complete = _operations.remove(key);
    if (complete != null) {
      complete();
    } else {
      _roots.remove(key)?.released.complete();
    }
  }
}
