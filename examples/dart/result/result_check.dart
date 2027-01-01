import 'dart:ffi';
import 'dart:typed_data';

import 'package:auth/auth.dart';

import 'proof_provider.dart';

typedef _SetNative = Uint32 Function();
typedef _SetDart = int Function();
typedef _VerifyNative = Uint32 Function(Pointer<DartAttachment>);
typedef _VerifyDart = int Function(Pointer<DartAttachment>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main() async {
  final library = PolyGlueNative.library;
  final setLogin = library.lookupFunction<_SetNative, _SetDart>('polyglue_fixture_set_login');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_proof');

  try {
    PolyGlueNative.check(setLogin());
    final login = ServiceRegistry.get(loginServiceService);
    const email = 'u\u0000sé💡@example.org';
    final accepted = await login.login(email, 'test').timeout(const Duration(seconds: 10));
    final rejected = await login.login(email, '').timeout(const Duration(seconds: 10));
    final loggedOut = await login.logout().timeout(const Duration(seconds: 10));
    final valid = login.validate(email);
    final invalid = login.validate('');

    check(accepted.isSuccess && accepted.value.userId == email, 'Typed session changed');
    check(rejected == Result<Session, LoginError>.failure(LoginError.invalidCredentials), 'Business failure changed');
    check(loggedOut == const VoidResult<String>.success(), 'Payload-free success changed');
    check(valid.isSuccess && valid.value == 42 && !invalid.isSuccess && invalid.error == 42, 'Result must preserve the tag for identical payload types');

    try {
      await login.login('', 'test').timeout(const Duration(seconds: 10));
      throw StateError('Expected an invocation failure');
    } on PolyGlueError catch (error) {
      check(error.status == PolyGlueStatus.providerFailed, 'Unexpected invocation status');
    }

    ServiceRegistry.set(loginProofService, ProofProvider());
    PolyGlueNative.check(verify(PolyGlueNative.attachment));

    final client = ServiceRegistry.get(loginProofService);
    final original = Uint8List.fromList([255, 0, 128]);
    final first = client.verify(original);
    final second = client.verify(original);
    original[0] = 0;
    check(first.isSuccess && first.value[0] == 255, 'Expected independent binary payload');
    check(first == second && first.hashCode == second.hashCode, 'Expected structural binary equality');
  } finally {
    await PolyGlue.close();
  }
}
