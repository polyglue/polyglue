import 'dart:isolate';

import 'package:accounts_domain/accounts_domain.dart';
import 'package:accounts_repository/accounts_repository.dart';

void expect(bool condition, String what) {
  if (!condition) {
    throw StateError('The check failed: $what');
  }
}

// Signs in and works through every repository operation from Dart, awaiting the C++ implementation on the isolate's event loop.
Future<void> main() async {
  try {
    final auth = Auth.create();
    final ana = User(BigInt.one, 'Ana', email: 'ana@example.com', loggedIn: true, status: UserStatus.active);
    expect(await auth.login('ana', 'correct-horse') == Result<User, LoginError>.success(ana), 'the signed in user');
    expect(await auth.login('ana', 'wrong') == Result<User, LoginError>.failure(LoginError.invalidCredentials), 'a wrong password is refused');

    final repository = UserRepository.shared();
    await repository.deleteAll();
    expect(await repository.count() == BigInt.zero, 'an empty repository');
    expect(await repository.save(ana) == ana, 'the saved user');
    final others = [User(BigInt.two, 'Bruno'), User(BigInt.from(3), 'Carla', email: 'carla@example.com', status: UserStatus.blocked)];
    final saved = await repository.saveAll(others);
    expect(saved.length == 2 && saved[0] == others[0] && saved[1] == others[1], 'the saved list');
    expect(await repository.count() == BigInt.from(3), 'three users');
    expect((await repository.findAll()).length == 3, 'every user');
    final blocked = await repository.findByStatus(UserStatus.blocked);
    expect(blocked.length == 1 && blocked.single.name == 'Carla', 'the blocked users');
    expect(await repository.findById(BigInt.two) == User(BigInt.two, 'Bruno', email: null, loggedIn: false, status: UserStatus.active), 'a user found by id with its defaults');
    expect(await repository.findById(BigInt.from(9)) == null, 'a missing user');
    expect(await repository.exists(BigInt.from(3)), 'an existing user');
    expect(await repository.delete(BigInt.from(3)), 'a removed user');
    expect(!await repository.delete(BigInt.from(3)), 'a user removed twice');
    expect(!await repository.exists(BigInt.from(3)), 'a removed user is gone');
    await repository.deleteAll();
    expect(await repository.count() == BigInt.zero, 'a cleared repository');

    // A worker isolate attaches to the app binary on its own first call, and closes PolyGlue before it ends.
    final counted = await Isolate.run(() async {
      try {
        return await UserRepository.shared().count();
      } finally {
        await PolyGlue.close();
      }
    });
    expect(counted == BigInt.zero, 'a count from a worker isolate');
  } finally {
    // The isolate stays attached to the app binary until the app closes PolyGlue, so the program ends here.
    await PolyGlue.close();
  }

  print('Dart accounts passed');
}
