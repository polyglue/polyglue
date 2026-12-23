# HTTP client

A C program sends HTTP requests through a client written in C++. The C++ provider runs one I/O thread with nonblocking sockets and `poll`, so no request gets its own thread and the C caller never waits for the network. The caller keeps a heartbeat running while a request is pending.

## Run the checks

From the repository root, with CMake and a C++20 compiler:

```sh
uv run --locked polyglue generate --config examples/http/module.yaml --target cpp --output build/generated-http
cmake -S examples/http -B build/http-client -DPOLYGLUE_GENERATED_DIR="$PWD/build/generated-http"
cmake --build build/http-client --parallel
ctest --test-dir build/http-client --output-on-failure
```

The test starts [fixture-server.py](fixture-server.py) on a free local port and runs the C checks against it. The server covers a delayed response, a chunked body split across writes, repeated `Set-Cookie` fields, an empty body, a request with and without a body, a 404 that is still a response, a disconnect in the middle of the body and a response that never comes.

The checks also prove that a cancelled request ends as `CANCELLED`, that a request past the client's deadline ends as `DEADLINE_EXCEEDED`, and that an `https://` URL or a header with a line break is rejected before anything is sent.

A Swift caller in [swift/HttpCheck.swift](swift/HttpCheck.swift) awaits the same client. It sends a 64 KiB `PolyGlueData` body to `/echo`, and the runtime counts exactly one copy, the response body. The `Buffers` step of `swift.yml` runs it with `run-check.py`, which starts the fixture server.

## Managed transports

[transport/transport.idl](transport/transport.idl) turns the roles around. Each managed runtime implements `HttpTransport` with its own nonblocking client, and C++ drives the fixture cases through whichever transport is in the service slot:

| Language | Transport | Check |
| --- | --- | --- |
| Swift | `URLSession` | [swift/TransportCheck.swift](transport/swift/TransportCheck.swift) |
| Objective-C | `NSURLSession` with a completion block | [objc/transport-check.m](transport/objc/transport-check.m) |
| Kotlin | `java.net.http.HttpClient` with `await` | [kotlin/TransportCheck.kt](transport/kotlin/TransportCheck.kt) |
| Java | `java.net.http.HttpClient` with `CompletableFuture` | [java/polyglue/example/TransportCheck.java](transport/java/polyglue/example/TransportCheck.java) |
| Dart | `dart:io` `HttpClient` | [dart/transport_check.dart](transport/dart/bin/transport_check.dart) |
| JS/TS | `fetch` in Node | [javascript/transport-check.mjs](transport/javascript/transport-check.mjs) |
| C# | `HttpClient` | [csharp/Program.cs](transport/csharp/Program.cs) |
| Python | `asyncio` streams with `async def` | [python/transport_check.py](transport/python/transport_check.py) |

`TransportFixture.verify` is a C++ coroutine in [cpp/transport-scenarios.hpp](transport/cpp/transport-scenarios.hpp). It awaits a plain response, a chunked body split across writes, a 404, a body sent and echoed back, an empty body, an absent body and a disconnect in the middle of the body, which must fail. It also cancels a fetch while the server holds its reply, which must end as cancelled, and lets the reply go afterwards. Then it starts eight requests that each wait 0.3 seconds at the server, and requires all of them within 1.5 seconds, where one after another they would take 2.4. The Objective-C, Kotlin, Java, Dart, JavaScript and C# checks change the body right after they start a fetch, and the server must still receive the original bytes. Each check then replaces its transport with a C++ one while the server holds a fetch. The new transport must answer at once, and the held fetch must still end with its reply. Swift, Objective-C, Kotlin and Java also close their language in between, which must report that it is still draining and succeed after the fetch ends. The C++ side never blocks the thread that called it, so the Dart, JavaScript and Python transports, which complete on that thread's own event loop, run too.

The `Buffers` step of `swift.yml`, the JVM step of `kotlin.yml`, the `Python` workflow and the `HTTP transport` steps of `objective-c.yml`, `java.yml`, `dart.yml`, `wasm.yml` and `csharp.yml` run the checks with `run-check.py`, which starts the fixture server and passes its port as the last argument.

## Blocking worker

[blocking/blocking.idl](blocking/blocking.idl) is the legacy blocking client of section 13.13. `BlockingHttpClient.requestBlocking` is C++ that opens one connection, waits for the whole reply and returns on the thread that called it, so an application calls it only from its own worker. Each check calls it from a worker while its main thread or event loop keeps a heartbeat. The fixture waits 0.3 seconds before it answers, so several heartbeats prove the main thread never waited, even on a busy machine where each sleep runs long. `NativeThread.current()` names the native thread, so each check also proves the worker made the call, ran the request and got the reply on one thread. A refused connection reaches the caller as a provider failure with the client's message.

The Swift, Objective-C, Kotlin and Java checks also close their language while a worker is blocked in `requestReporting`, which holds a function of the caller. The server keeps the reply until the close was tried, so the order is always the same: the close reports that it is still draining, the function never runs, the blocked call returns with a closed attachment, and the next close succeeds. They also close from inside a function C++ is calling, which ends at its time limit instead of waiting for itself.

| Language | Worker | Check |
| --- | --- | --- |
| C | A `pthread` | [c/worker-check.c](blocking/c/worker-check.c) |
| C++ | A `std::thread` | [cpp/worker-check.cpp](blocking/cpp/worker-check.cpp) |
| Swift | A `Thread` | [swift/BlockingCheck.swift](blocking/swift/BlockingCheck.swift) |
| Objective-C | An `NSThread` | [objc/blocking-check.m](blocking/objc/blocking-check.m) |
| Kotlin | `withContext` on an injected single-thread dispatcher | [kotlin/BlockingCheck.kt](blocking/kotlin/BlockingCheck.kt) |
| Java | An `ExecutorService` | [java/polyglue/example/BlockingCheck.java](blocking/java/polyglue/example/BlockingCheck.java) |
| Python | A `threading.Thread`, while the call releases the interpreter | [python/blocking_check.py](blocking/python/blocking_check.py) |
| Dart | `Isolate.run` with its own client | [dart/blocking_check.dart](blocking/dart/bin/blocking_check.dart) |
| C# | A `Thread` | [csharp/Program.cs](blocking/csharp/Program.cs) |

JavaScript has no blocking client, because a blocking call would stop the browser or Node event loop, so the module declares no `wasm` target. The `Blocking HTTP worker` steps of `cxx.yml`, `swift.yml` and `objective-c.yml`, the JVM step of `kotlin.yml`, the `Python` workflow, `Execute the Java blocking worker with CheckJNI` in `java.yml`, `Blocking worker isolate` in `dart.yml` and `Generate, build and run the C# blocking worker` in `csharp.yml` run the checks with `run-check.py`.

## How it differs from the specification sketch

- An async operation passes a `DataRef` only as a direct argument or result. So the response is an `HttpExchange` object with a `body()` method, and a request body is the second argument of `send`. A request without a body uses `request`, which keeps an absent body different from an empty one.
- The transport speaks plain HTTP/1.1 without TLS. The on-demand `HTTP live` workflow sends a GET to `http://httpbin.org/get` and reports a network failure separately from the local checks.
- Name lookup uses `getaddrinfo` on the I/O thread, which blocks that thread for the lookup. The local checks use a numeric address.
