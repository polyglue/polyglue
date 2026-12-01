import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:polyglue_generated_auth/polyglue.dart';

import 'proof_provider.dart';

typedef _BindNative = Uint32 Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _BindDart = int Function(Pointer<PolyGlueToken>, Pointer<PolyGlueToken>);
typedef _VerifyNative = Uint32 Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);
typedef _VerifyDart = int Function(Pointer<DartAttachment>, Pointer<PolyGlueToken>);

void check(bool condition, String message) {
  if (!condition) {
    throw StateError(message);
  }
}

Future<void> main(List<String> args) async {
  final library = DynamicLibrary.open(File(args.single).resolveSymbolicLinksSync());
  final bind = library.lookupFunction<_BindNative, _BindDart>('polyglue_fixture_bind_login');
  final verify = library.lookupFunction<_VerifyNative, _VerifyDart>('polyglue_fixture_verify_proof');
  final bindings = NativeBindings.attach(library);
  final context = bindings.openContext();
  final owner = bindings.bindNative(context, bind);
  final proof = bindings.bindLoginProof(context, ProofProvider());

  try {
    await bindings
        .connectLoginService(owner, (login) async {
          const email = 'u\u0000sé💡@example.org';
          final accepted = await login.login(email, 'test');
          final rejected = await login.login(email, '');
          final loggedOut = await login.logout();
          final valid = login.validate(email);
          final invalid = login.validate('');

          check(accepted.isSuccess && accepted.value.userId == email, 'Typed session changed');
          check(rejected == Result<Session, LoginError>.failure(LoginError.InvalidCredentials), 'Business failure changed');
          check(loggedOut == const VoidResult<String>.success(), 'Payload-free success changed');
          check(valid.isSuccess && valid.value == 42 && !invalid.isSuccess && invalid.error == 42, 'Result must preserve the tag for identical payload types');

          try {
            await login.login('', 'test');
            throw StateError('Expected an invocation failure');
          } on PolyGlueError catch (error) {
            check(error.status == PolyGlueStatus.providerFailed, 'Unexpected invocation status');
          }
        })
        .timeout(const Duration(seconds: 10));

    proof.withNativeOwner((attachment, token) => PolyGlueError.check(verify(attachment, token)));

    bindings.connectLoginProof(proof, (client) {
      final original = Uint8List.fromList([255, 0, 128]);
      final first = client.verify(original);
      final second = client.verify(original);
      original[0] = 0;
      check(first.isSuccess && first.value[0] == 255, 'Expected independent binary payload');
      check(first == second && first.hashCode == second.hashCode, 'Expected structural binary equality');
    });
  } finally {
    proof.close();
    owner.close();
    await bindings.drainCallbacks();
    context.close();
    bindings.close();
  }
}
