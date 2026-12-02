import 'dart:ffi';

import 'package:household/household.dart';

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

Future<void> main() async {
  final library = PolyGlue.library;
  final setNative = library.lookupFunction<_ServiceNative, _ServiceCall>('polyglue_fixture_set_native');
  final nativeVerify = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_verify');
  final nativeRejectWords = library.lookupFunction<_AttachedNative, _AttachedCall>('polyglue_fixture_reject_words');

  try {
    final sharing = Sharing.Read | Sharing.Remote;
    check(sharing.bits == 2147483649 && sharing == Sharing.All && sharing.hashCode == Sharing.All.hashCode, 'Flags preserve bit 31 and structural equality');
    check((sharing & Sharing.Remote) == Sharing.Remote && (sharing ^ Sharing.Read) == Sharing.Remote && ~Sharing.Read == Sharing.Remote, 'Flags operators keep the known bits');
    check(Sharing.fromBits(0) == Sharing.None && Availability.fromRawValue(-2147483648) == Availability.Default, 'Raw values preserve empty flags and the signed minimum');
    rejects(PolyGlueStatus.invalidArgument, () => Sharing.fromBits(2));
    rejects(PolyGlueStatus.invalidArgument, () => Sharing.fromBits(0x100000001));
    rejects(PolyGlueStatus.invalidArgument, () => Availability.fromRawValue(42));

    check(setNative() == 0, 'C++ sets the configuration service');
    final configuration = ServiceRegistry.get<Configuration>();
    final input = Envelope(Settings(Availability.Default, sharing));
    final returned = configuration.configure(input);
    check(returned == input && returned.hashCode == input.hashCode, 'Nested enums and flags survive a native round trip');
    check(configuration.select(Availability.Default, Sharing.None) == Availability.Current, 'Empty flags survive a direct call');
    rejects(PolyGlueStatus.invalidDescriptor, configuration.invalidResult);
    check(nativeRejectWords(PolyGlue.attachment) == 0, 'FFI rejects oversized nominal words before narrowing');

    ServiceRegistry.set<Configuration>(CheckingConfiguration());
    check(nativeVerify(PolyGlue.attachment) == 0, 'C++ calls the Dart provider with direct and nested nominal values');
  } finally {
    await PolyGlue.close();
  }

  print('Dart enum and flags interop passed');
}
