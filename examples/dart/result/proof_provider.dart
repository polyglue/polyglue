import 'dart:typed_data';

import 'package:auth/auth.dart';

final class ProofProvider implements LoginProof {
  @override
  Result<Uint8List, LoginError> verify(Uint8List proof) {
    if (proof.isEmpty) {
      return Result.failure(LoginError.invalidCredentials);
    }

    // The implementation owns the bytes it received, so a change to them stays in Dart.
    final answer = Uint8List.fromList(proof);
    proof[0] = 0;
    return Result.success(answer);
  }
}
