import 'dart:ffi';

import 'dart_attachment.dart';
import 'native_call.dart';
import 'native_token.dart';
import 'native_view.dart';

/// Where a function writes the details of its failure.
typedef Details = Pointer<Pointer<Void>>;

typedef CallFunction = Uint32 Function(Pointer<NativeCall> call);
typedef ImplementFunction = Uint32 Function(Pointer<Void> object);
typedef LeaseFunction = Uint32 Function(Pointer<Void> cookie, NativeView view);
typedef InvokeFunction = Uint32 Function(Uint32 key, Uint32 method, Pointer<Uint8> arguments, Uint64 size, Pointer<Void> request, Pointer<Void> job);
typedef NotifyFunction = Void Function(Uint32 key);

/// The functions of the runtime and of the Dart support that the app binary exports. Each one is found when it is first used.
final class NativeFunctions {
  NativeFunctions(this._library);

  final DynamicLibrary _library;

  late final abi = _library.lookupFunction<Uint32 Function(), int Function()>('polyglue_dart_abi');
  late final allocate = _library.lookupFunction<Pointer<Void> Function(Size), Pointer<Void> Function(int)>('polyglue_dart_allocate');
  late final free = _library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_dart_free');
  late final attach = _library
      .lookupFunction<
        Uint32 Function(Pointer<Void>, Pointer<NativeFunction<InvokeFunction>>, Pointer<NativeFunction<NotifyFunction>>, Pointer<Pointer<DartAttachment>>, Pointer<NativeToken>),
        int Function(Pointer<Void>, Pointer<NativeFunction<InvokeFunction>>, Pointer<NativeFunction<NotifyFunction>>, Pointer<Pointer<DartAttachment>>, Pointer<NativeToken>)
      >('polyglue_dart_attach');
  late final run = _library.lookupFunction<Void Function(Pointer<DartAttachment>), void Function(Pointer<DartAttachment>)>('polyglue_dart_run');
  late final closeServices = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>), int Function(Pointer<DartAttachment>)>('polyglue_dart_close_services');
  late final detach = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint64), int Function(Pointer<DartAttachment>, int)>('polyglue_dart_detach');

  late final call = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<NativeFunction<CallFunction>>, Pointer<NativeCall>), int Function(Pointer<DartAttachment>, Pointer<NativeFunction<CallFunction>>, Pointer<NativeCall>)>('polyglue_dart_call');
  late final implement = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<NativeFunction<ImplementFunction>>, Uint32, Pointer<NativeToken>, Details), int Function(Pointer<DartAttachment>, Pointer<NativeFunction<ImplementFunction>>, int, Pointer<NativeToken>, Details)>('polyglue_dart_implement');
  late final keyOf = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint64, Uint64), int Function(Pointer<DartAttachment>, int, int)>('polyglue_dart_key');
  late final answer = _library.lookupFunction<Uint32 Function(Pointer<Void>, Pointer<Uint8>, Uint64), int Function(Pointer<Void>, Pointer<Uint8>, int)>('polyglue_dart_answer');
  late final refuse = _library.lookupFunction<Void Function(Pointer<Void>, Uint32, NativeView, NativeView, NativeView), void Function(Pointer<Void>, int, NativeView, NativeView, NativeView)>('polyglue_dart_refuse');
  late final complete = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>, Pointer<Uint8>, Uint64, Details), int Function(Pointer<DartAttachment>, Pointer<Void>, Pointer<Uint8>, int, Details)>('polyglue_dart_complete');
  late final fail = _library.lookupFunction<Void Function(Pointer<DartAttachment>, Pointer<Void>, Uint32, NativeView), void Function(Pointer<DartAttachment>, Pointer<Void>, int, NativeView)>('polyglue_dart_fail');
  late final watchOperation = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Uint32), int Function(Pointer<DartAttachment>, NativeToken, int)>('polyglue_dart_async_watch');
  late final take = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Uint32, Pointer<NativeCall>), int Function(Pointer<DartAttachment>, NativeToken, int, Pointer<NativeCall>)>('polyglue_dart_async_take');

  late final release = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint64, NativeToken), int Function(Pointer<DartAttachment>, int, NativeToken)>('polyglue_dart_release');
  late final retainProvider = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeToken>, Details), int Function(NativeToken, Pointer<NativeToken>, Details)>('polyglue_provider_retain_wire');
  late final retainWeak = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeToken>, Details), int Function(NativeToken, Pointer<NativeToken>, Details)>('polyglue_weak_retain_wire');
  late final retainData = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeToken>, Details), int Function(NativeToken, Pointer<NativeToken>, Details)>('polyglue_data_retain_wire');
  late final hold = _library.lookupFunction<Uint32 Function(NativeToken, NativeToken, Details), int Function(NativeToken, NativeToken, Details)>('polyglue_attachment_hold_wire');
  late final weaken = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeToken>, Details), int Function(NativeToken, Pointer<NativeToken>, Details)>('polyglue_provider_weaken_wire');
  late final upgrade = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeToken>, Pointer<Uint32>, Details), int Function(NativeToken, Pointer<NativeToken>, Pointer<Uint32>, Details)>('polyglue_weak_upgrade_wire');
  late final supports = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Pointer<Void>, Details), int Function(Pointer<DartAttachment>, NativeToken, Pointer<Void>, Details)>('polyglue_dart_supports');

  late final subscribe = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Pointer<NativeToken>), int Function(Pointer<DartAttachment>, NativeToken, Pointer<NativeToken>)>('polyglue_dart_stream_subscribe');
  late final request = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Uint64), int Function(Pointer<DartAttachment>, NativeToken, int)>('polyglue_dart_stream_request');
  late final watchItem = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Uint32), int Function(Pointer<DartAttachment>, NativeToken, int)>('polyglue_dart_stream_watch');
  late final next = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken, Pointer<Uint8>, Pointer<NativeCall>), int Function(Pointer<DartAttachment>, NativeToken, Pointer<Uint8>, Pointer<NativeCall>)>('polyglue_dart_stream_take');
  late final cancel = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, NativeToken), int Function(Pointer<DartAttachment>, NativeToken)>('polyglue_dart_stream_cancel');
  late final createStream = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Uint32, Pointer<Pointer<Void>>, Pointer<NativeToken>), int Function(Pointer<DartAttachment>, int, Pointer<Pointer<Void>>, Pointer<NativeToken>)>('polyglue_dart_stream_create');
  late final watchDemand = _library.lookupFunction<Uint32 Function(Pointer<Void>, Uint32), int Function(Pointer<Void>, int)>('polyglue_dart_stream_demand');
  late final offer = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>, Pointer<Uint8>, Uint64, Details), int Function(Pointer<DartAttachment>, Pointer<Void>, Pointer<Uint8>, int, Details)>('polyglue_dart_stream_offer');
  late final finish = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>, Uint32, NativeView, NativeView, NativeView), int Function(Pointer<DartAttachment>, Pointer<Void>, int, NativeView, NativeView, NativeView)>('polyglue_dart_stream_finish');

  late final setService = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>, NativeToken), int Function(Pointer<DartAttachment>, Pointer<Void>, NativeToken)>('polyglue_dart_service_set');
  late final clearService = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>), int Function(Pointer<DartAttachment>, Pointer<Void>)>('polyglue_dart_service_clear');
  late final getService = _library.lookupFunction<Uint32 Function(Pointer<Void>, Pointer<NativeToken>), int Function(Pointer<Void>, Pointer<NativeToken>)>('polyglue_dart_service_get');
  late final containsService = _library.lookupFunction<Uint32 Function(Pointer<Void>, Pointer<Uint8>), int Function(Pointer<Void>, Pointer<Uint8>)>('polyglue_dart_service_contains');
  late final offerService = _library.lookupFunction<Uint32 Function(Pointer<DartAttachment>, Pointer<Void>, NativeToken), int Function(Pointer<DartAttachment>, Pointer<Void>, NativeToken)>('polyglue_dart_service_offer');

  late final context = _library.lookupFunction<Uint32 Function(Pointer<NativeToken>, Details), int Function(Pointer<NativeToken>, Details)>('polyglue_runtime_context_wire');
  late final allocateData = _library.lookupFunction<Uint32 Function(NativeToken, Uint64, Pointer<NativeToken>, Details), int Function(NativeToken, int, Pointer<NativeToken>, Details)>('polyglue_data_allocate_wire');
  late final copyData = _library.lookupFunction<Uint32 Function(NativeToken, NativeView, Pointer<NativeToken>, Details), int Function(NativeToken, NativeView, Pointer<NativeToken>, Details)>('polyglue_data_copy_wire');
  late final dataSize = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<Uint64>, Details), int Function(NativeToken, Pointer<Uint64>, Details)>('polyglue_data_size_wire');
  late final sliceData = _library.lookupFunction<Uint32 Function(NativeToken, Uint64, Uint64, Pointer<NativeToken>, Details), int Function(NativeToken, int, int, Pointer<NativeToken>, Details)>('polyglue_data_slice_wire');
  late final readData = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeFunction<LeaseFunction>>, Pointer<Void>, Details), int Function(NativeToken, Pointer<NativeFunction<LeaseFunction>>, Pointer<Void>, Details)>('polyglue_data_read_wire');
  late final writeData = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<NativeFunction<LeaseFunction>>, Pointer<Void>, Details), int Function(NativeToken, Pointer<NativeFunction<LeaseFunction>>, Pointer<Void>, Details)>('polyglue_data_write_wire');
  late final lendData = _library.lookupFunction<Uint32 Function(NativeToken, Pointer<Uint8>, Uint64, Uint8, Pointer<NativeToken>, Details), int Function(NativeToken, Pointer<Uint8>, int, int, Pointer<NativeToken>, Details)>('polyglue_data_lend_wire');
  late final revokeData = _library.lookupFunction<Uint32 Function(NativeToken, Details), int Function(NativeToken, Details)>('polyglue_data_revoke_wire');
  late final dataCopyCount = _library.lookupFunction<Void Function(Pointer<Uint64>, Pointer<Uint64>), void Function(Pointer<Uint64>, Pointer<Uint64>)>('polyglue_data_copy_count_wire');

  late final detailsOperation = _library.lookupFunction<NativeView Function(Pointer<Void>), NativeView Function(Pointer<Void>)>('polyglue_error_details_operation_wire');
  late final detailsPhase = _library.lookupFunction<NativeView Function(Pointer<Void>), NativeView Function(Pointer<Void>)>('polyglue_error_details_phase_wire');
  late final detailsMessage = _library.lookupFunction<NativeView Function(Pointer<Void>), NativeView Function(Pointer<Void>)>('polyglue_error_details_message_wire');
  late final destroyDetails = _library.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>('polyglue_error_details_destroy_wire');

  /// The functions the VM calls when the collector drops a ticket and when the isolate ends.
  late final drop = _library.lookup<NativeFunction<Void Function(Pointer<Void>)>>('polyglue_dart_drop');
  late final isolateEnd = _library.lookup<NativeFunction<Void Function(Pointer<Void>)>>('polyglue_dart_isolate_end');
}
