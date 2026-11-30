# Share services between layers with service slots

An app often has a C++ core and a platform layer in Swift or Kotlin. Each layer has code the other layers need. Service slots let one layer set an implementation of an interface and let every other layer get it by the interface type. No layer needs to know which language implements the service.

This page builds two examples from start to finish:

1. A `Translator` implemented and set in C++, used from Swift and Kotlin.
2. A `MediaPlayer` implemented and set in Swift or Kotlin, used from C++ and from Swift or Kotlin itself.

Both examples run in CI. The full code is in [examples/registry](../examples/registry), [examples/apple/registry](../examples/apple/registry) and [examples/android](../examples/android).

Service slots are available in C, C++, Swift and Kotlin. Objective-C, Dart and JavaScript support is coming.

## The idea in one minute

- A service is an implementation of an IDL interface. Nothing else is needed: no special keyword and no base class.
- Every interface has one service slot for the whole app. `ServiceRegistry` is how you reach the slots.
- `set` puts an implementation in the slot. If the slot already had one, the new one replaces it. The last set wins.
- `get` returns the service as the interface type. Every call goes to the implementation that is in the slot at that moment, in whatever language it lives. You can call `get` before any layer sets the service.
- `clear` empties the slot. It never brings back an earlier implementation.
- `observe` tells you when the service changed, so you can read its new data.
- You never open or close anything. PolyGlue starts its runtime the first time you use it.

## Step 1: describe the services in IDL

Create `services.idl`. The interfaces say what each service can do.

```idl
/// Translates short phrases. The C++ layer implements and sets it.
interface Translator {
    translate(text: string, language: string): string;
}

/// Plays audio or video. Swift on Apple platforms and Kotlin on Android implement and set it.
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

## Example 1: a C++ service used from Swift and Kotlin

### Implement it in C++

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

### Set it at startup

The C++ core sets its services in its own startup function. Your app already calls something like it when it starts the core.

```cpp
class ServicesCore {
   public:
    static polyglue_status start() {
        try {
            polyglue::ServiceRegistry::set<services::Translator>(std::make_shared<CppTranslator>());
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }
    }
};

extern "C" polyglue_status services_start(void) {
    return ServicesCore::start();
}
```

The app calls `services_start()` once. In the examples, Swift and Kotlin call it when they start.

### Use it from Swift

```swift
let translator = try ServiceRegistry.get(Translator.self)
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
ServiceRegistry.get(Translator::class).use { translator ->
    val greeting = translator.translate("hello", "pt")
}
```

Import the generated extension functions from the module package, for example `polyglue.generated.services.get`. Generated Kotlin interfaces implement `AutoCloseable`. Close a service you got with `get` when you no longer need it, or use `use { }` as above. An error thrown by the C++ implementation arrives as a `PolyGlueRuntimeError`.

## Example 2: a platform media player used from C++

This time the platform layer owns the implementation, because only Swift and Kotlin can talk to the platform media APIs.

### Implement and set it in Swift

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

try ServiceRegistry.set(MediaPlayer.self, SwiftMediaPlayer(data: data))
```

The player is isolated to the main actor, as AVFoundation expects. PolyGlue calls it there even when C++ calls from another thread.

### Implement and set it in Kotlin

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
ServiceRegistry.set(MediaPlayer::class, KotlinMediaPlayer(), scope)
```

An async Kotlin service needs a `CoroutineScope`. PolyGlue runs each call in that scope, here on the Android main thread. Cancel the scope only after you clear the service. The example in [KotlinMediaPlayer.kt](../examples/registry/android/KotlinMediaPlayer.kt) prepares the player asynchronously.

### Use it from C++

C++ gets the player by type and calls it. It does not know whether Swift or Kotlin implements it.

```cpp
const auto player = polyglue::ServiceRegistry::get<services::MediaPlayer>();
player->play(url).get();
player->pause().get();
```

`play` returns a `polyglue::Future<void>`. Here `.get()` waits for the platform player. Call it from a worker thread, not from the main thread that runs the player.

### Use it from Swift or Kotlin itself

The layer that set the service can get it back like any other layer.

```swift
let player = try ServiceRegistry.get(MediaPlayer.self)
try await player.play(url: url)
try await player.pause()
```

```kotlin
ServiceRegistry.get(MediaPlayer::class).use { player ->
    player.play(url)
    player.pause()
}
```

### Clear it

```swift
try ServiceRegistry.clear(MediaPlayer.self)
```

```kotlin
ServiceRegistry.clear(MediaPlayer::class)
```

After this, every call on the player fails with `POLYGLUE_MISSING_SERVICE`, in every language. Calls that already started finish on the old player. The slot stays empty until a layer sets a player again.

## The last set wins

Any layer can set the same interface. Every caller then reaches the newest implementation, including references obtained earlier with `get`.

```cpp
const auto translator = polyglue::ServiceRegistry::get<services::Translator>();

polyglue::ServiceRegistry::set<services::Translator>(std::make_shared<CppTranslator>());
translator->translate("hello", "pt");

polyglue::ServiceRegistry::set<services::Translator>(std::make_shared<ServerTranslator>());
translator->translate("hello", "pt");
```

The first call reaches `CppTranslator` and the second reaches `ServerTranslator`. If Swift or Kotlin sets a `Translator` later, the same `translator` reaches that one. Clearing never brings an earlier implementation back.

## Read and change the service's data

A service often has data that changes, such as the position of a player. Read and change that data through the interface's methods, for example `position(): float64` and `setVolume(volume: float32)`.

Other languages call these methods from their own threads. The implementation owns its data, so it protects the data with its own lock.

```cpp
class BatteryDevice final : public DeviceService {
   public:
    std::int32_t batteryLevel() override {
        const std::lock_guard lock(mutex);
        return level;
    }

    void drain(std::int32_t amount) {
        {
            const std::lock_guard lock(mutex);
            level -= amount;
        }

        polyglue::ServiceRegistry::notify<DeviceService>();
    }

   private:
    std::mutex mutex;
    std::int32_t level = 100;
};
```

`notify` tells every observer that the data changed. Call it after you release your lock.

## Observe changes

Observers hear about every `set`, `clear` and `notify` of a service. The signal carries no data. The observer reads the new values through the service's methods, like a store subscription. When changes come quickly, several of them can arrive as one signal.

In C++, the handler runs on the thread that made the change. It is never called twice at the same time, and it is not called when you start observing. Keep the returned observation alive while you want signals.

```cpp
const auto device = polyglue::ServiceRegistry::get<DeviceService>();

auto observation = polyglue::ServiceRegistry::observe<DeviceService>([device] {
    if (polyglue::ServiceRegistry::contains<DeviceService>()) {
        std::printf("battery %d\n", device->batteryLevel());
    }
});
```

In Swift, `observe` returns an `AsyncStream`. It yields once at the start, so you can show the current data at once, and again after every change. Stop the loop to stop observing.

```swift
for await _ in try ServiceRegistry.observe(MediaPlayer.self) {
    let available = try ServiceRegistry.contains(MediaPlayer.self)
    print(available)
}
```

In Kotlin, `observe` returns a `Flow<Unit>`. It emits once when you start collecting and again after every change. Cancel the collecting coroutine to stop observing.

```kotlin
scope.launch {
    ServiceRegistry.observe(MediaPlayer::class).collect {
        val available = ServiceRegistry.contains(MediaPlayer::class)
    }
}
```

## Check before you call

`contains` tells you whether the slot holds an implementation right now.

```cpp
if (polyglue::ServiceRegistry::contains<services::MediaPlayer>()) {
    // ...
}
```

```swift
let available = try ServiceRegistry.contains(MediaPlayer.self)
```

```kotlin
val available = ServiceRegistry.contains(MediaPlayer::class)
```

The answer can change right after you read it, because another layer can set or clear the service at any time.

## Errors

| Status | Meaning |
| --- | --- |
| `POLYGLUE_MISSING_SERVICE` | The slot is empty when you call the service |
| `POLYGLUE_INCOMPATIBLE_CONTRACT` | Another build set a different version of the interface with the same name |
| `POLYGLUE_INVALID_ORIGIN` | The implementation was bound in a context you opened yourself in C, not in the app's runtime |

C++ throws `polyglue::RuntimeError`, Swift and Kotlin throw `PolyGlueRuntimeError`, and C returns the status. A failure of the implementation itself reaches the caller as is. PolyGlue never tries another implementation.

## Next steps

- [Getting started](getting-started.md) builds a first module from scratch.
- [IDL feature guide](idl-feature-guide.md) lists everything you can write in an IDL file.
- [Configuration](configuration.md) explains `module.yaml`.
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md) and [JavaScript](languages/javascript.md).
