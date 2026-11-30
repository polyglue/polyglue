# Share services between layers with the service registry

An app often has a C++ core and a platform layer in Swift or Kotlin. Each layer has code the other layers need. The service registry lets one layer register an implementation of an interface and lets any other layer get that implementation by its interface type. No layer needs to know which language implements the service.

This page builds two examples from start to finish:

1. A `Translator` implemented and registered in C++, used from Swift and Kotlin.
2. A `MediaPlayer` implemented and registered in Swift or Kotlin, used from C++ and from Swift or Kotlin itself.

Both examples run in CI. The full code is in [examples/registry](../examples/registry), [examples/apple/registry](../examples/apple/registry) and [examples/android](../examples/android).

The registry is available in C, C++, Swift and Kotlin. Objective-C, Dart and JavaScript support is planned.

## The idea in one minute

- A service is an implementation of an IDL interface. Nothing else is needed: no special keyword and no base class.
- `register` puts an implementation in the registry and returns a registration. The service stays available while the registration is open.
- `get` returns the service as the interface type. Calls go to the implementation, in whatever language it lives.
- `unregister` removes the service. Code that already holds the service keeps working with it.
- All layers share one registry: the default registry of the context the app selected at startup.

## Step 1: describe the services in IDL

Create `services.idl`. The interfaces say what each service can do.

```idl
/// Translates short phrases. The C++ layer implements and registers it.
interface Translator {
    translate(text: string, language: string): string;
}

/// Plays audio or video. Swift on Apple platforms and Kotlin on Android implement and register it.
interface MediaPlayer {
    async play(url: string): void;
    async pause(): void;
}
```

`MediaPlayer` uses `async` operations because playing media takes time and platform players run on the main thread. The caller waits without blocking that thread.

Create `module.yaml` next to it.

```yaml
module:
  name: services
sources: [services.idl]
```

## Step 2: generate the code

Generate C++ for the core and the platform language for the app.

```bash
polyglue generate --config module.yaml --target cpp --output generated/cpp
polyglue generate --config module.yaml --target swift --output generated/swift
polyglue generate --config module.yaml --target kotlin --output generated/kotlin
```

Each folder also contains the matching PolyGlue support files. Add them to your build as the [C++](languages/cpp.md), [Swift](languages/swift.md) and [Kotlin](languages/kotlin.md) guides show.

## Step 3: start the runtime in C++

One layer owns the runtime. Here the C++ core opens a context, selects it as the default and registers its own services. `ServiceRegistry::global()` is the default registry of the selected context.

```cpp
class ServicesHost {
   public:
    polyglue_status start() {
        const auto opened = polyglue_context_open(&context);

        if (opened != POLYGLUE_OK) {
            return opened;
        }

        try {
            selection.emplace(polyglue::DefaultContext::select(context));
            auto registry = polyglue::ServiceRegistry::global();
            translator.emplace(registry.registerService<Translator>(std::make_shared<CppTranslator>()));
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }
    }

   private:
    polyglue_token context{};
    std::optional<polyglue::DefaultContext> selection;
    std::optional<polyglue::ServiceRegistration> translator;
};
```

The app calls `start()` once, before Swift or Kotlin use the registry. In the examples, a small C function `services_start()` calls it, and Swift or Kotlin call that function at startup.

## Example 1: a C++ service used from Swift and Kotlin

### Implement and register it in C++

The implementation is an ordinary C++ class that derives from the generated interface.

```cpp
class CppTranslator final : public services::Translator {
   public:
    std::string translate(std::string text, std::string language) override {
        const auto found = phrases.find({text, language});

        if (found == phrases.end()) {
            throw polyglue::RuntimeError(POLYGLUE_INVALID_ARGUMENT);
        }

        return found->second;
    }

   private:
    const std::map<std::pair<std::string, std::string>, std::string> phrases{{{"hello", "pt"}, "olá"}, {{"hello", "es"}, "hola"}};
};
```

The `start()` function above registered it:

```cpp
auto registration = registry.registerService<Translator>(std::make_shared<CppTranslator>());
```

Keep the `ServiceRegistration` alive. When it is destroyed, the service is removed.

### Use it from Swift

```swift
let registry = try ServiceRegistry.global
let translator = try registry.get(Translator.self)
let greeting = try translator.translate(text: "hello", language: "pt")
```

`translator` is an ordinary Swift object that conforms to the generated `Translator` protocol. An error thrown by the C++ implementation arrives as a `PolyGlueRuntimeError` with the same status.

```swift
do {
    _ = try translator.translate(text: "goodbye", language: "pt")
} catch let error as PolyGlueRuntimeError {
    print(error.status == POLYGLUE_INVALID_ARGUMENT)
}
```

Swift releases the service when the last reference to `translator` goes away.

### Use it from Kotlin

```kotlin
ServiceRegistry.global.get(Translator::class).use { translator ->
    val greeting = translator.translate("hello", "pt")
}
```

Import the generated extension functions from the module package, for example `polyglue.generated.services.get`. Generated Kotlin interfaces implement `AutoCloseable`. Close a service you got from the registry when you no longer need it, or use `use { }` as above. An error thrown by the C++ implementation arrives as a `PolyGlueRuntimeError`.

## Example 2: a platform media player used from C++

This time the platform layer owns the implementation, because only Swift and Kotlin can talk to the platform media APIs.

### Implement and register it in Swift

```swift
@MainActor
final class SwiftMediaPlayer: MediaPlayer {
    private let player: AVAudioPlayer

    init(data: Data) throws {
        player = try AVAudioPlayer(data: data)
    }

    func play(url: String) async throws {
        guard player.play() else {
            throw PolyGlueRuntimeError(status: POLYGLUE_PROVIDER_FAILED)
        }
    }

    func pause() async throws {
        player.pause()
    }
}

let registry = try ServiceRegistry.global
let registration = try registry.register(MediaPlayer.self, SwiftMediaPlayer(data: data))
```

The player is isolated to the main actor, as AVFoundation expects. PolyGlue calls it there even when C++ calls from another thread.

### Implement and register it in Kotlin

```kotlin
internal class KotlinMediaPlayer : MediaPlayer {
    private var player: android.media.MediaPlayer? = null

    override suspend fun play(url: String) {
        val player = player ?: android.media.MediaPlayer().also { player = it }
        player.reset()
        player.setDataSource(url)
        player.prepare()
        player.start()
    }

    override suspend fun pause() {
        player?.pause()
    }
}

val main = Handler(Looper.getMainLooper()).asCoroutineDispatcher()
val scope = CoroutineScope(main + SupervisorJob())
val registration = ServiceRegistry.global.register(MediaPlayer::class, KotlinMediaPlayer(), scope)
```

An async Kotlin service needs a `CoroutineScope`. PolyGlue runs each call in that scope, here on the Android main thread. Cancel the scope only after you close the registration. The example in [KotlinMediaPlayer.kt](../examples/registry/android/KotlinMediaPlayer.kt) prepares the player asynchronously.

### Use it from C++

C++ gets the player by type and calls it. It does not know whether Swift or Kotlin implements it.

```cpp
const auto player = polyglue::ServiceRegistry::global().get<MediaPlayer>();
player->play(url).get();
player->pause().get();
```

`play` returns a `polyglue::Future<void>`. Here `.get()` waits for the platform player. Call it from a worker thread, not from the main thread that runs the player.

### Use it from Swift or Kotlin itself

The layer that registered the service can get it back like any other layer.

```swift
let player = try registry.get(MediaPlayer.self)
try await player.play(url: url)
try await player.pause()
```

```kotlin
ServiceRegistry.global.get(MediaPlayer::class).use { player ->
    player.play(url)
    player.pause()
}
```

### Remove it

```swift
try registration.unregister()
```

```kotlin
registration.unregister()
registration.close()
```

After this, `get` fails with `POLYGLUE_MISSING_SERVICE`, and C++ code that asks for the player sees the same error. A Swift registration is also removed when the `ServiceRegistration` object is released, and a Kotlin registration when it is closed.

## Step 4: shut down

Remove the C++ registrations, clear the default selection and close the context.

```cpp
translator.reset();
selection.reset();
polyglue_context_close(context);
polyglue_context_await_closed(context, 5000);
polyglue_context_release(context);
```

Release every service reference first, in every language. Closing the context waits until nothing uses it anymore.

## Check before you get

`contains` tells you whether a service is registered right now.

```cpp
if (registry.contains<MediaPlayer>()) {
    // ...
}
```

```swift
let available = try registry.contains(MediaPlayer.self)
```

```kotlin
val available = ServiceRegistry.global.contains(MediaPlayer::class)
```

The answer can change right after you read it, because another layer can register or remove the service at any time.

## Fixed and dynamic lookups

By default, `get` returns a fixed reference. It keeps the implementation that was registered at that moment, even if that registration is later removed or replaced.

A dynamic reference follows the registry. Each call goes to the service that is registered at the time of the call. You can take a dynamic reference before anything is registered.

```cpp
const auto device = registry.get<DeviceService>(polyglue::LookupMode::Dynamic);
```

```swift
let device = try registry.get(DeviceService.self, mode: .dynamic)
```

```kotlin
val device = registry.get(DeviceService::class, LookupMode.DYNAMIC)
```

When nothing is registered, a call through a dynamic reference fails with `POLYGLUE_MISSING_SERVICE`.

## Registration policies

`register` takes an optional policy. It decides what happens when the interface already has a service.

| Policy | What happens | When you remove the new service |
| --- | --- | --- |
| Reject (default) | The registration fails with `POLYGLUE_DUPLICATE_REGISTRATION` | Nothing changes |
| Replace | The new service replaces every earlier registration | Nothing is left |
| Scoped override | The new service goes on top and the earlier one waits below | The earlier service becomes active again |

```cpp
auto overlay = registry.registerService<DeviceService>(std::make_shared<PlatformDevice>(previous), polyglue::RegistrationPolicy::ScopedOverride);
```

```swift
let overlay = try registry.register(DeviceService.self, PlatformDevice(), policy: .scopedOverride)
```

```kotlin
val overlay = registry.register(DeviceService::class, PlatformDevice(), RegistrationPolicy.SCOPED_OVERRIDE)
```

An override can wrap the earlier service. Get it with a fixed lookup before you register the override, and call it from your implementation. The registry never falls back to another service by itself.

## More than one registry

Most apps only need the global registry. A library that wants its own set of services can create a separate registry in the same context. It never sees the services of the default registry.

```cpp
auto scoped = polyglue::ServiceRegistry::create(context);
auto registration = scoped.registerService<DeviceService>(std::make_shared<BaseDevice>());
scoped.close();
```

`close()` ends lookups and registrations in that registry. References already taken keep working. The default registry of a context closes only when the context shuts down.

## Errors

| Status | Meaning |
| --- | --- |
| `POLYGLUE_MISSING_SERVICE` | Nothing is registered for the interface |
| `POLYGLUE_DUPLICATE_REGISTRATION` | The Reject policy found a registered service |
| `POLYGLUE_MISSING_DEFAULT_SELECTION` | The app has not selected a default context, so there is no global registry |
| `POLYGLUE_CLOSED_REGISTRY` | The registry was closed |
| `POLYGLUE_CLOSED_CONTEXT` | The context is shutting down |
| `POLYGLUE_INCOMPATIBLE_CONTRACT` | Another build registered a different version of the interface with the same name |

C++ throws `polyglue::RuntimeError`, Swift and Kotlin throw `PolyGlueRuntimeError`, and C returns the status.

## Next steps

- [Getting started](getting-started.md) builds a first module from scratch.
- [IDL feature guide](idl-feature-guide.md) lists everything you can write in an IDL file.
- [Configuration](configuration.md) explains `module.yaml`.
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md) and [JavaScript](languages/javascript.md).
