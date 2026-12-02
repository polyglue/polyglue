import 'dart:typed_data';

import 'package:auth/auth.dart';

final class ProofProvider implements LoginProof {
  @override
  Result<Uint8List, LoginError> verify(Uint8List proof) {
    if (proof.isEmpty) {
      return Result.failure(LoginError.InvalidCredentials);
    }

    final captured = Result<Uint8List, LoginError>.success(proof);
    proof[0] = 0;
    return captured;
  }
}
