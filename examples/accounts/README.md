# Accounts

A fake sign-in and a user repository written in C++, called from every language PolyGlue generates. The app has two modules that compile into one app binary:

- [domain/user.idl](domain/user.idl) declares the `User` record and the `UserStatus` enum.
- [repository/user-repository.idl](repository/user-repository.idl) imports the domain and declares `UserRepository` with async operations and `Auth`, whose `login` returns `Result<User, LoginError>`.

The C++ implementation is in [cpp](cpp). `MemoryUserRepository` keeps users in memory by id, and `FixtureAuth` signs in one fictional account, `ana` with the password `correct-horse`, and refuses every other pair with `LoginError.InvalidCredentials`. No server, database or authentication framework takes part, and no code writes a password anywhere.

The two module YAML files also set `naming.files`, so every language compiles and runs with [file names](../../docs/configuration.md#-file-names) other than the default ones: PascalCase in the domain and snake_case in the repository. Their `formatting` settings change the line length, the blank lines, the braces, the quotes and the order of the imports in each language that honors them, so the same checks prove that a changed [layout](../../docs/configuration.md#-formatting) still compiles.

## Run the C++ Check

From the repository root, with CMake and a C++20 compiler:

```sh
uv run --locked polyglue generate --config examples/polyglue.yaml --module domain --target cpp --output build/accounts-domain-cpp
uv run --locked polyglue generate --config examples/polyglue.yaml --module repository --target cpp --output build/accounts-repository-cpp
cmake -S examples/accounts/cpp -B build/accounts-consumer -DPOLYGLUE_DOMAIN_CPP_BUNDLE="$PWD/build/accounts-domain-cpp" -DPOLYGLUE_REPOSITORY_CPP_BUNDLE="$PWD/build/accounts-repository-cpp"
cmake --build build/accounts-consumer --parallel
ctest --test-dir build/accounts-consumer --output-on-failure
```

## What Every Check Does

Each check signs in and compares the whole `User` it gets back, then gets the typed refusal for a wrong password. It then clears the repository and calls every operation: `save` and `saveAll` return records and lists, `findById` returns a user and a missing one, `findByStatus` filters a list, `count` returns an integer, `exists` and `delete` return a bool and `deleteAll` returns nothing. Last, a thread or isolate the check creates counts the users again, which [Threads and Isolates](../../docs/threading.md) shows in every language. JavaScript runs on one thread, so its check has no worker.

C and C++ reserve the word `delete`, so the IDL names that operation `remove` there with `@c.name` and `@cpp.name`. Every other language calls it `delete`.

## Every Language

Each workflow step generates fresh bindings, builds the app binary with the C++ implementation and runs the check:

| Language | Check | Workflow step |
| --- | --- | --- |
| C | [c/accounts-check.c](c/accounts-check.c) | `Accounts` in `c.yml` |
| C++ | [cpp/accounts-check.cpp](cpp/accounts-check.cpp) | `Accounts` in `cxx.yml` |
| C# | [csharp/Program.cs](csharp/Program.cs) | `Accounts` in `csharp.yml` |
| Dart | [dart/bin/accounts_check.dart](dart/bin/accounts_check.dart) | `Accounts` in `dart.yml` |
| Java | [java/accounts/sample/AccountsCheck.java](java/accounts/sample/AccountsCheck.java) | `Execute the accounts fixture with CheckJNI` in `java.yml` |
| JavaScript and TypeScript | [wasm/accounts-check.mjs](wasm/accounts-check.mjs) and [wasm/types-check.mts](wasm/types-check.mts) | `Accounts` in `wasm.yml` |
| Kotlin | [kotlin/accounts/sample/AccountsCheck.kt](kotlin/accounts/sample/AccountsCheck.kt) | `Execute the accounts fixture on the JVM with CheckJNI` in `kotlin.yml` |
| Objective-C | [objc/accounts-check.m](objc/accounts-check.m) | `Accounts` in `objective-c.yml` |
| Python | [python/accounts_check.py](python/accounts_check.py) | `Accounts` in `python-bindings.yml` |
| Swift | [swift/AccountsCheck.swift](swift/AccountsCheck.swift) | `Accounts` in `swift.yml` |

Both modules declare Java and Kotlin, so Kotlin uses the models of the Java bundles and the two bindings can live in one app.

## What Is Not Covered

- The checks are command-line programs. They have no UI.
- The implementation completes every operation at once, so the checks do not cover a slow provider or cancellation. [Native async](../native-async) covers those.
