# Share services between layers with service slots

An app often has a C++ core, a platform layer in Swift, Objective-C or Kotlin, and maybe a Dart or JavaScript layer on top. Each layer has code the other layers need. Service slots let one layer set an implementation of an interface and let every other layer get it by the interface type. No layer needs to know which language implements the service.

PolyGlue has two ways to reach an implementation. A `static` factory creates objects implemented in C++, as in Djinni: every language calls `Greeter.create(...)` and passes objects as ordinary arguments and results. [Getting started](getting-started.md) shows it. A service slot, described on this page, holds one shared instance for the whole app, set by the language that implements it and reached from every platform. Use a slot when several layers must share the same object, whichever language implements it.

This page builds one example from start to finish: a media player. A player has commands that change it, data that changes all the time and several layers that read that data. The page shows, for every language, how to implement the player, set it, get it, call it, read its status and observe its changes.

The full code is in [examples/player](../examples/player) and runs in CI:

| Language | Player | Where it runs |
| --- | --- | --- |
| C++ | Keeps time without sound | Linux, with ASan and UBSan |
| C | Keeps time without sound | Linux, with ASan and UBSan |
| Swift | `AVAudioPlayer` | macOS and the iOS simulator |
| Objective-C | `AVAudioPlayer` | macOS |
| Kotlin | Android `MediaPlayer` | The Android emulator |
| Dart | Keeps time with a `Stopwatch` | Linux, macOS and Windows |
| JavaScript and TypeScript | The browser audio element | Node and Chromium |

Dart on the command line has no audio output, so the Dart player only keeps time. A Flutter app would wrap an audio plugin the same way.

## The idea in one minute

- A service is an implementation of an IDL interface. There is no special keyword and no base class.
- Every interface has one service slot for the whole app. `ServiceRegistry` is how you reach the slots.
- `set` puts an implementation in the slot. If the slot already had one, the new one replaces it. The last set wins. When the interface names its languages with markers such as `+cpp` or `+kotlin`, only those languages have `set` in C++, Swift and Kotlin. `get`, `observe`, `contains` and `clear` exist in every language.
- `get` returns the service as the interface type. Every call goes to the implementation that is in the slot at that moment, in whatever language it lives. You can call `get` before any layer sets the service.
- `clear` empties the slot. It never brings back an earlier implementation.
- `notify` tells observers that the service's data changed, and `observe` lets you hear about every change.
- You never open or close anything. PolyGlue starts its runtime the first time you use it.

## Describe the service in IDL

The record says what the player is doing. The interface says what the player can do.

```idl
/// What a media player is doing right now.
record PlayerStatus {
    url: optional<string>;
    playing: bool;
    position: float64;
    length: float64;
    volume: float32;
}

/// Plays audio or video. Any layer can implement it and set it as the service.
interface MediaPlayer {
    load(url: string): void;
    play(): void;
    pause(): void;
    seek(position: float64): void;
    setVolume(volume: float32): void;
    status(): PlayerStatus;
}
```

`module.yaml` names the module and picks the names for some languages.

```yaml
module:
  name: player
sources: [player.idl]
targets:
  cpp:
    namespace: player
  objc:
    module: PlayerKit
    prefix: PK
  kotlin:
    package: polyglue.example.player
```

Generate C++ for the core and the language of each layer that uses the player.

```bash
polyglue generate --config module.yaml --target cpp --output generated/cpp
polyglue generate --config module.yaml --target swift --output generated/swift
polyglue generate --config module.yaml --target kotlin --output generated/kotlin
```

Each folder also contains the PolyGlue support files. The [language guides](#next-steps) show how to add them to your build.

## Data lives in the implementation

The player's data, such as its position and volume, belongs to the implementation. Other layers read it with `status()` and change it with commands such as `setVolume`.

Other languages call the implementation from their own threads. So each implementation protects its data with its own lock: `std::mutex` in C++, a pthread mutex in C, `Mutex` in Swift, `@synchronized` in Objective-C and `synchronized` in Kotlin. Dart and JavaScript need no lock, because their implementations always run on one thread.

When the data changes, the implementation calls `notify`. Observers then read the new values through `status()`. Call `notify` after you release your lock.

## The C++ core starts with a silent player

The C++ core sets its services in its own startup function, like any other initialization your app already does. There is no host to build and no context to open.

```cpp
polyglue_status PlayerCore::start() {
    try {
        polyglue::ServiceRegistry::set<MediaPlayer>(std::make_shared<SilentPlayer>(180));
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status player_core_start(void) {
    return player::example::PlayerCore::start();
}
```

The app calls `player_core_start()` once. From then on every layer can get the player. When a platform layer sets a real player later, every caller reaches the real one from its next call on.

The C++ core also offers two small functions that use whichever player is the service. The examples use them to show C++ controlling a player written in another language.

```cpp
polyglue_status PlayerCore::play(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        player->load(url);
        player->play();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

polyglue_status PlayerCore::position(double& seconds) {
    try {
        seconds = polyglue::ServiceRegistry::get<MediaPlayer>()->status().position;
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
```

## C++

### Implement it

The implementation is an ordinary class that derives from the generated interface. This one keeps time like a real player without producing sound. The full class is [silent-player.hpp](../examples/player/native/silent-player.hpp).

```cpp
class SilentPlayer final : public MediaPlayer {
   public:
    explicit SilentPlayer(double mediaLength) : mediaLength(mediaLength) {}

    void play() override {
        {
            const std::lock_guard lock(mutex);

            if (!loadedUrl) {
                throw polyglue::RuntimeError(polyglue::Status::InvalidState);
            }

            playing = true;
            startedAt = Clock::now();
        }

        changed();
    }

    void setVolume(float level) override {
        {
            const std::lock_guard lock(mutex);
            volume = std::clamp(level, 0.0f, 1.0f);
        }

        changed();
    }

    PlayerStatus status() override {
        const std::lock_guard lock(mutex);
        return {loadedUrl, playing, currentPosition(), loadedUrl ? mediaLength : 0.0, volume};
    }

   private:
    static void changed() { polyglue::ServiceRegistry::notify<MediaPlayer>(); }

    // load, pause, seek, currentPosition and the fields follow the same pattern.
};
```

### Set it

```cpp
polyglue::ServiceRegistry::set<MediaPlayer>(std::make_shared<SilentPlayer>(180));
```

### Use it

```cpp
const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
player->load("file:///music/song.mp3");
player->setVolume(0.5f);
player->play();
player->seek(42);

const auto status = player->status();
std::printf("%s at %.1f of %.1f seconds\n", status.playing ? "playing" : "paused", status.position, status.length);
```

### Observe it

The handler runs on the thread that made the change. It is never called twice at the same time, and it is not called when you start observing. Keep the returned observation alive while you want signals.

```cpp
auto observation = polyglue::ServiceRegistry::observe<MediaPlayer>([player] {
    const auto status = player->status();
    std::printf("position %.1f\n", status.position);
});
```

Destroy the observation or call `observation.close()` to stop.

## C (function tables)

### Implement it

C fills the generated function table with its own functions. A pthread mutex guards the player's fields. The full code is [player-c.c](../examples/player/native/player-c.c).

```c
typedef struct c_player {
    pthread_mutex_t mutex;
    char url[256];
    uint8_t loaded;
    uint8_t playing;
    double position;
    double length;
    float volume;
} c_player;

static void announce_change(void) {
    (void)polyglue_service_notify(polyglue_player_interface_media_player_service_key());
}

static polyglue_status POLYGLUE_CALL player_set_volume(void* cookie, float volume) {
    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    player->volume = volume < 0 ? 0 : volume > 1 ? 1 : volume;
    pthread_mutex_unlock(&player->mutex);
    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_status(void* cookie, polyglue_submit_polyglue_player_call_media_player_status submit, void* resultCookie) {
    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    const polyglue_player_value_player_status status = {{player->loaded, {(const uint8_t*)player->url, strlen(player->url)}}, player->playing, player->position, player->length, player->volume};
    const polyglue_status submitted = submit(resultCookie, status);
    pthread_mutex_unlock(&player->mutex);
    return submitted;
}

static const polyglue_player_interface_media_player_table player_table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_player_interface_media_player_table)}, player_load, player_play, player_pause, player_seek, player_set_volume, player_status};
```

### Set it

Bind the table in the app's runtime, set the owner as the service and release your owner.

```c
polyglue_token context = {{0, 0}, 0, 0};
polyglue_token owner = {{0, 0}, 0, 0};
const polyglue_service_key key = polyglue_player_interface_media_player_service_key();

polyglue_runtime_context(&context);
polyglue_player_interface_media_player_bind(context, &player_table, implementation, player_destroy, &owner);
polyglue_service_set(key, owner);
polyglue_provider_release(owner);
```

### Use it

```c
static const char url[] = "file:///music/song.mp3";
polyglue_token player = {{0, 0}, 0, 0};
polyglue_owned_polyglue_player_value_player_status status = {0};

polyglue_service_get(key, &player);
polyglue_player_call_media_player_load(player, (polyglue_bytes_view){(const uint8_t*)url, sizeof(url) - 1});
polyglue_player_call_media_player_play(player);
polyglue_player_call_media_player_status(player, &status);
printf("position %.1f\n", status.position);
polyglue_owned_polyglue_player_value_player_status_clear(&status);
```

Release the player with `polyglue_provider_release(player)` when you are done. Every call returns a status. Check it in real code.

### Observe it

C passes a function pointer and a pointer to your data. `destroy` runs once after the observation closes and its last signal returns.

```c
static void POLYGLUE_CALL count_signal(void* data) {
    ++*(int*)data;
}

static void POLYGLUE_CALL keep_counter(void* data) {
    (void)data;
}
```

```c
int signals = 0;
polyglue_notification notification = {&signals, count_signal, keep_counter};
polyglue_token observation = {{0, 0}, 0, 0};
polyglue_service_observe(context, key, &notification, &observation);
```

Close it with `polyglue_service_observation_close(observation)`.

## Swift

### Implement it

The Swift player wraps `AVAudioPlayer`. A `Mutex` from the Synchronization module guards the player, and a task announces progress while it plays. The full class is [SwiftMediaPlayer.swift](../examples/player/apple/SwiftMediaPlayer.swift).

```swift
final class SwiftMediaPlayer: MediaPlayer, Sendable {
    private struct State {
        var url: String?
        var player: AVAudioPlayer?
        var ticker: Task<Void, Never>?
    }

    private let state = Mutex(State())

    func setVolume(volume: Float) throws {
        state.withLock { $0.player?.volume = volume }
        try ServiceRegistry.notify(MediaPlayer.self)
    }

    func status() throws -> PlayerStatus {
        state.withLock { current in
            let player = current.player
            return PlayerStatus(url: current.url, playing: player?.isPlaying ?? false, position: player?.currentTime ?? 0, length: player?.duration ?? 0, volume: player?.volume ?? 1)
        }
    }

    // load, play, pause and seek follow the same pattern. play starts this ticker:
    private static func tick() async {
        while !Task.isCancelled {
            try? await Task.sleep(for: .milliseconds(250))
            try? ServiceRegistry.notify(MediaPlayer.self)
        }
    }
}
```

The implementation must be `Sendable`, because other languages call it from their threads.

### Set it

```swift
try ServiceRegistry.set(MediaPlayer.self, SwiftMediaPlayer())
```

### Use it

```swift
let player = try ServiceRegistry.get(MediaPlayer.self)
try player.load(url: "file:///music/song.mp3")
try player.play()
try player.setVolume(volume: 0.25)

let status = try player.status()
print(status.playing, status.position, status.length)
```

### Observe it

`observe` returns an `AsyncStream`. It yields once at the start, so you can show the current status at once, and again after every change. Stop the loop to stop observing.

```swift
for await _ in try ServiceRegistry.observe(MediaPlayer.self) {
    let status = try player.status()
    print(status.position)
}
```

## Objective-C

### Implement it

The Objective-C player also wraps `AVAudioPlayer`. Every method takes the player's lock with `@synchronized`. The full class is [ObjcMediaPlayer.m](../examples/player/apple/objc/ObjcMediaPlayer.m).

```objc
@implementation ObjcMediaPlayer {
    NSString *storedUrl;
    AVAudioPlayer *storedPlayer;
}

- (BOOL)setVolume:(float)volume error:(NSError **)error {
    @synchronized(self) {
        storedPlayer.volume = volume;
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (PKPlayerStatus *)statusWithError:(NSError **)error {
    (void)error;

    @synchronized(self) {
        return [[PKPlayerStatus alloc] initWithUrl:storedUrl playing:storedPlayer.playing position:storedPlayer.currentTime length:storedPlayer.duration volume:storedPlayer == nil ? 1 : storedPlayer.volume];
    }
}

// load, play, pause and seek follow the same pattern.
@end
```

### Set it

Each interface has a generated service class, here `PKMediaPlayerService`.

```objc
NSError *error = nil;
[PKMediaPlayerService set:[[ObjcMediaPlayer alloc] init] error:&error];
```

### Use it

```objc
id<PKMediaPlayer> player = [PKMediaPlayerService getWithError:&error];
[player load:@"file:///music/song.mp3" error:&error];
[player playWithError:&error];

PKPlayerStatus *status = [player statusWithError:&error];
NSLog(@"%d %f %f", status.playing, status.position, status.length);
```

### Observe it

The block runs on the dispatch queue you choose after every change. Keep the observation while you want signals, and call `close` to stop.

```objc
dispatch_queue_t queue = dispatch_get_main_queue();
PolyGlueObjcServiceObservation *observation = [PKMediaPlayerService observeOnQueue:queue handler:^{
    NSError *readError = nil;
    NSLog(@"position %f", [player statusWithError:&readError].position);
} error:&error];
```

Swift sees the same class as `MediaPlayerService` with throwing methods, for example `try MediaPlayerService.get()`.

## Kotlin

### Implement it

The Kotlin player wraps Android's `MediaPlayer`. Every method holds the player's lock with `synchronized`, and a main-thread ticker announces progress while it plays. The full class is [KotlinMediaPlayer.kt](../examples/player/android/KotlinMediaPlayer.kt).

```kotlin
internal class KotlinMediaPlayer : MediaPlayer {
    private val lock = Any()
    private var player: AndroidMediaPlayer? = null
    private var url: String? = null
    private var volume = 1f

    override fun setVolume(volume: Float) {
        synchronized(lock) {
            player?.setVolume(volume, volume)
            this.volume = volume
        }

        ServiceRegistry.notify(MediaPlayer::class)
    }

    override fun status(): PlayerStatus = synchronized(lock) {
        val current = player
        PlayerStatus(url, current?.isPlaying ?: false, (current?.currentPosition ?: 0) / 1000.0, (current?.duration ?: 0) / 1000.0, volume)
    }

    // load, play, pause, seek and close follow the same pattern.
}
```

### Set it

The service functions are generated as extension functions in your package. Import them from there.

```kotlin
import polyglue.example.player.MediaPlayer
import polyglue.example.player.set
import polyglue.support.ServiceRegistry

ServiceRegistry.set(MediaPlayer::class, KotlinMediaPlayer())
```

### Use it

`get` returns an `AutoCloseable` reference. Close it when you are done, or use `use { }`.

```kotlin
ServiceRegistry.get(MediaPlayer::class).use { player ->
    player.load("file:///music/song.mp3")
    player.play()
    player.setVolume(0.25f)

    val status = player.status()
    println("${status.position} of ${status.length}")
}
```

### Observe it

`observe` returns a `Flow<Unit>`. It emits once when you start collecting and again after every change. Changes that arrive while the collector is busy collapse into one. Cancel the coroutine to stop observing.

```kotlin
scope.launch {
    ServiceRegistry.observe(MediaPlayer::class).collect {
        val status = player.status()
        progress.value = status.position
    }
}
```

## Dart

### Implement it

The Dart player keeps time with a `Stopwatch`. Dart calls its implementation only on its own isolate, so it needs no lock. The full class is [dart_media_player.dart](../examples/dart/player/dart_media_player.dart).

```dart
final class DartMediaPlayer implements MediaPlayer {
  DartMediaPlayer(this.services, this.mediaLength);

  final ServiceRegistry services;
  final double mediaLength;
  final clock = Stopwatch();
  String? url;
  double offset = 0;
  double volume = 1;

  @override
  void setVolume(double volume) {
    this.volume = volume.clamp(0, 1).toDouble();
    services.notify<MediaPlayer>();
  }

  @override
  PlayerStatus status() {
    final position = (offset + clock.elapsedMicroseconds / 1e6).clamp(0, mediaLength).toDouble();
    return PlayerStatus(clock.isRunning, position, url == null ? 0 : mediaLength, volume, url: url);
  }

  // load, play, pause and seek follow the same pattern.
}
```

### Set it

The services of a module hang off its `NativeBindings`.

```dart
final bindings = NativeBindings.attach(library);
final services = bindings.services;
services.set<MediaPlayer>(DartMediaPlayer(services, 90));
```

Other languages can call a Dart implementation only while Dart is calling into native code through PolyGlue, because Dart runs it on its isolate. A call from another thread fails without entering Dart. So a Dart player suits a Dart app that controls it itself. When C++ must call the player from its own threads, implement it in Swift, Kotlin or C++ instead.

### Use it

```dart
final player = services.get<MediaPlayer>();
player.load('file:///music/song.mp3');
player.play();
player.seek(42);

final status = player.status();
print('${status.position} of ${status.length}');
```

### Observe it

`observe` returns a `Stream<void>`. It emits once when you start listening and again after every change. Cancel the subscription to stop.

```dart
final subscription = services.observe<MediaPlayer>().listen((_) {
  print(player.status().position);
});
```

Before the isolate ends, call `await services.close()`. It clears the slots Dart set, closes Dart's observations and releases Dart's service references. Then close the bindings.

```dart
await subscription.cancel();
await services.close();
await bindings.drainCallbacks();
bindings.close();
```

## JavaScript and TypeScript

### Implement it

The JavaScript player wraps the browser's audio element. JavaScript runs on one thread, so it needs no lock. The element's events announce every change, including progress. The full class is [browser-media-player.mjs](../examples/wasm/player/browser-media-player.mjs).

```js
export class BrowserMediaPlayer {
    #audio = new Audio();
    #url = null;
    #PlayerStatus;

    constructor(services, MediaPlayer, PlayerStatus) {
        this.#PlayerStatus = PlayerStatus;
        const changed = () => services.notify(MediaPlayer);

        for (const event of ["loadedmetadata", "play", "pause", "timeupdate", "volumechange", "ended"]) {
            this.#audio.addEventListener(event, changed);
        }
    }

    load(url) {
        this.#url = url;
        this.#audio.src = url;
        this.#audio.load();
    }

    setVolume(volume) {
        this.#audio.volume = Math.min(Math.max(volume, 0), 1);
    }

    status() {
        const length = Number.isFinite(this.#audio.duration) ? this.#audio.duration : 0;
        return new this.#PlayerStatus(!this.#audio.paused, this.#audio.currentTime, length, Math.fround(this.#audio.volume), { url: this.#url });
    }

    // play, pause and seek call the audio element the same way.
}
```

### Set it

Every interface has a runtime export with the same name. It is the token for the service.

```js
import { MediaPlayer, PlayerStatus, loadBindings } from "./generated/polyglue-wasm.mjs";

const { services } = await loadBindings(createModule);
services.set(MediaPlayer, new BrowserMediaPlayer(services, MediaPlayer, PlayerStatus));
```

### Use it

`get` returns a reference with a `close` method. Close it when you are done.

```js
const player = services.get(MediaPlayer);
player.load("https://example.com/song.mp3");
player.play();

const status = player.status();
console.log(status.position, status.length);
```

In TypeScript, `set`, `get` and `observe` are typed by the token, so `services.get(MediaPlayer)` returns a `MediaPlayer`.

### Observe it

The listener runs in a microtask after every change, never inside the call that made the change. It is not called when you start observing.

```js
const observation = services.observe(MediaPlayer, () => {
    console.log(player.status().position);
});
```

Call `observation.close()` to stop.

## The last set wins

The examples follow the same story in every language:

1. The C++ core starts and sets its silent player.
2. The layer under test gets the player, controls it and reads its status. The C++ player answers.
3. The layer sets its own player. Every reference obtained earlier with `get` reaches the new player from its next call on, in every language.
4. C++ calls `player_core_play` and `player_core_position`, and they reach the new player.
5. A layer calls `clear`. Every later call fails with the missing service status until a layer sets a player again. The silent player never comes back.

A call that already started finishes on the player it started on. The old player is released after its last call returns.

When a layer leaves before the app ends, such as a Dart isolate that calls `services.close()`, PolyGlue clears the slots that layer set. A cleared slot stays empty until a layer sets it again.

## Check before you call

`contains` tells you whether the slot holds an implementation right now.

```cpp
const bool available = polyglue::ServiceRegistry::contains<MediaPlayer>();
```

```swift
let available = try ServiceRegistry.contains(MediaPlayer.self)
```

```kotlin
val available = ServiceRegistry.contains(MediaPlayer::class)
```

```dart
final available = services.contains<MediaPlayer>();
```

```js
const available = services.contains(MediaPlayer);
```

The answer can change right after you read it, because another layer can set or clear the service at any time.

## Async services

A service can also have `async` operations, for example a player whose `play` waits until the platform player is ready. C++, Swift, Kotlin and Dart callers then wait without blocking. Kotlin needs a `CoroutineScope` when it sets an async service, and PolyGlue runs each call in that scope:

```kotlin
ServiceRegistry.set(MediaPlayer::class, AsyncKotlinPlayer(), scope)
```

[examples/registry](../examples/registry) has a C++ `Translator` used from Swift and Kotlin, and an async `MediaPlayer` set by Swift or Kotlin and used from C++. Objective-C and JavaScript generate synchronous operations only, so their services use synchronous interfaces like the player above.

## Errors

| Status | C | C++ | Swift | Objective-C | Kotlin | Dart | JS/TS | Meaning |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Missing service | `POLYGLUE_MISSING_SERVICE` | `Status::MissingService` | `.missingService` | `PolyGlueStatusMissingService` | `PolyGlueStatus.MissingService` | `PolyGlueStatus.missingService` | `"missingService"` | The slot is empty when you call the service |
| Incompatible contract | `POLYGLUE_INCOMPATIBLE_CONTRACT` | `Status::IncompatibleContract` | `.incompatibleContract` | `PolyGlueStatusIncompatibleContract` | `PolyGlueStatus.IncompatibleContract` | `PolyGlueStatus.incompatibleContract` | `"incompatibleContract"` | Another build set a different version of the interface with the same name |
| Invalid origin | `POLYGLUE_INVALID_ORIGIN` | `Status::InvalidOrigin` | `.invalidOrigin` | `PolyGlueStatusInvalidOrigin` | `PolyGlueStatus.InvalidOrigin` | `PolyGlueStatus.invalidOrigin` | `"invalidOrigin"` | The implementation was bound in a context you opened yourself in C, not in the app's runtime |

C++ throws `polyglue::RuntimeError`, Swift and Kotlin throw `PolyGlueRuntimeError`, Objective-C returns an `NSError`, Dart and JavaScript throw `PolyGlueError`, and C returns the status. A failure of the implementation itself reaches the caller as is. PolyGlue never tries another implementation.

## Next steps

- [Getting started](getting-started.md) builds a first module from scratch.
- [IDL feature guide](idl-feature-guide.md) lists everything you can write in an IDL file.
- [Configuration](configuration.md) explains `module.yaml`.
- Language guides: [C](languages/c.md), [C++](languages/cpp.md), [Swift](languages/swift.md), [Kotlin](languages/kotlin.md), [Objective-C](languages/objective-c.md), [Dart](languages/dart.md), [JavaScript](languages/javascript.md), [Python](languages/python.md) and [C#](languages/csharp.md).
