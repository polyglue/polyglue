import 'package:auth_flutter/auth_flutter.dart';

// A Dart login service that the hot restart check sets in the slot, so the slot holds an implementation of the isolate that the restart ends.
final class RestartLoginService implements LoginService {
  @override
  Future<Result<Session, LoginError>> login(String email, String password) async {
    return Result.failure(LoginError.Unavailable);
  }
}
