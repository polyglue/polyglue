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
| Kotlin | `java.net.http.HttpClient` with `await` | [kotlin/TransportCheck.kt](transport/kotlin/TransportCheck.kt) |
| Java | `java.net.http.HttpClient` with `CompletableFuture` | [java/polyglue/example/TransportCheck.java](transport/java/polyglue/example/TransportCheck.java) |
| Dart | `dart:io` `HttpClient` | [dart/transport_check.dart](transport/dart/transport_check.dart) |
| JS/TS | `fetch` in Node | [javascript/transport-check.mjs](transport/javascript/transport-check.mjs) |
| C# | `HttpClient` | [csharp/Program.cs](transport/csharp/Program.cs) |

`TransportFixture.verify` is a C++ coroutine in [cpp/transport-scenarios.hpp](transport/cpp/transport-scenarios.hpp). It awaits a plain response, a chunked body split across writes, a 404, a body sent and echoed back and a disconnect in the middle of the body, which must fail. Then it starts eight requests that each wait 0.3 seconds at the server, and requires all of them within 1.5 seconds, where one after another they would take 2.4. It never blocks the thread that called it, so the Dart and JavaScript transports, which complete on that thread's own event loop, run too. Python and Objective-C have no async implementations yet, so they have no transport.

The `Buffers` step of `swift.yml`, the JVM step of `kotlin.yml` and the `HTTP transport` steps of `java.yml`, `dart.yml`, `wasm.yml` and `csharp.yml` run the checks with `run-check.py`, which starts the fixture server and passes its port as the last argument.

## How it differs from the specification sketch

- An async operation passes a `DataRef` only as a direct argument or result. So the response is an `HttpExchange` object with a `body()` method, and a request body is the second argument of `send`. A request without a body uses `request`, which keeps an absent body different from an empty one.
- The transport speaks plain HTTP/1.1 without TLS. The on-demand `HTTP live` workflow sends a GET to `http://httpbin.org/get` and reports a network failure separately from the local checks.
- Name lookup uses `getaddrinfo` on the I/O thread, which blocks that thread for the lookup. The local checks use a numeric address.
