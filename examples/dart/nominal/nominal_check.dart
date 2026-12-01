import 'dart:ffi';
import 'dart:io';

import 'package:polyglue_generated_modes/polyglue_generated_modes.dart';

import 'checking_configuration.dart';

typedef _ServiceNative = Uint32 Function();
typedef _ServiceCall = int Function();
typedef _AttachedNative = Uint32 Function(Pointer<DartAttachment>);
typedef _AttachedCall = int Function(Pointer<DartAttachment>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

void rejects(PolyGlueStatus status, void Function() operation) {
  try {
    operation();
  } on PolyGlueError catch (error) {
    check(error.status == status, 'Expected status $status, received ${error.status}');
    return;
  }

  throw StateError('Expected the call to fail with status $status');
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final setNative = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_set_native');
  final nativeVerify = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_verify');
  final nativeRejectWords = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_reject_words');
  final bindings = NativeBindings.attach(library);
  final services = bindings.services;

  try {
    final access = Access.Read | Access.Remote;
    check(access.bits == 2147483649 && access == Access.All && access.hashCode == Access.All.hashCode, 'Flags preserve bit 31 and structural equality');
    check((access & Access.Remote) == Access.Remote && (access ^ Access.Read) == Access.Remote && ~Access.Read == Access.Remote, 'Flags operators keep the known bits');
    check(Access.fromBits(0) == Access.None && Mode.fromRawValue(-2147483648) == Mode.Default, 'Raw values preserve empty flags and the signed minimum');
    rejects(PolyGlueStatus.invalidArgument, () => Access.fromBits(2));
    rejects(PolyGlueStatus.invalidArgument, () => Access.fromBits(0x100000001));
    rejects(PolyGlueStatus.invalidArgument, () => Mode.fromRawValue(42));

    check(setNative() == 0, 'C++ sets the configuration service');
    final configuration = services.get<Configuration>();
    final input = Envelope(Settings(Mode.Default, access));
    final returned = configuration.configure(input);
    check(returned == input && returned.hashCode == input.hashCode, 'Nested enums and flags survive a native round trip');
    check(configuration.select(Mode.Default, Access.None) == Mode.Current, 'Empty flags survive a direct call');
    rejects(PolyGlueStatus.invalidDescriptor, configuration.invalidResult);
    check(nativeRejectWords(bindings.attachment) == 0, 'FFI rejects oversized nominal words before narrowing');

    services.set<Configuration>(CheckingConfiguration());
    check(nativeVerify(bindings.attachment) == 0, 'C++ calls the Dart provider with direct and nested nominal values');
  } finally {
    await services.close();
    await bindings.drainCallbacks();
    bindings.close();
  }

  print('Dart enum and flags interop passed');
}
