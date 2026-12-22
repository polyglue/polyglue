#ifndef POLYGLUE_DART_VM_HPP
#define POLYGLUE_DART_VM_HPP

#include <cstdint>
#include <cstring>

namespace polyglue::dart {

// The functions of the Dart VM that tell which isolate a thread runs. The VM hands its function table to Dart as NativeApi.initializeApiDLData, and the functions are resolved from it by name, so no Dart SDK header is compiled into the app.
class Vm {
   public:
    using Isolate = void*;
    using Port = std::int64_t;

    // Only the major version changes the layout of the table. A VM that lacks a function this support needs is refused.
    static bool resolve(const void* data, Vm& output) noexcept {
        const auto* api = static_cast<const Api*>(data);

        if (api == nullptr || api->major != majorVersion || api->functions == nullptr) {
            return false;
        }

        output.storedCurrentIsolate = reinterpret_cast<CurrentIsolate>(find(api->functions, "Dart_CurrentIsolate"));
        output.storedMainPort = reinterpret_cast<MainPort>(find(api->functions, "Dart_GetMainPortId"));
        output.storedOwnsIsolate = reinterpret_cast<OwnsIsolate>(find(api->functions, "Dart_GetCurrentThreadOwnsIsolate"));
        return output.storedCurrentIsolate != nullptr && output.storedMainPort != nullptr && output.storedOwnsIsolate != nullptr;
    }

    // The isolate the calling thread runs now, or null on a thread that runs none.
    Isolate currentIsolate() const noexcept {
        return storedCurrentIsolate();
    }

    // The main port of the current isolate, which exists only while the calling thread runs one.
    Port mainPort() const noexcept {
        return storedMainPort();
    }

    // Whether the isolate of the port is pinned to the calling thread, as Flutter pins its UI isolate, even while the isolate is idle.
    bool ownsIsolate(Port port) const noexcept {
        return storedOwnsIsolate(port);
    }

   private:
    using Function = void (*)();
    using CurrentIsolate = Isolate (*)();
    using MainPort = Port (*)();
    using OwnsIsolate = bool (*)(Port);

    struct Entry {
        const char* name;
        Function function;
    };

    struct Api {
        int major;
        int minor;
        const Entry* functions;
    };

    static constexpr int majorVersion = 2;

    static Function find(const Entry* entry, const char* name) noexcept {
        for (; entry->name != nullptr; ++entry) {
            if (std::strcmp(entry->name, name) == 0) {
                return entry->function;
            }
        }

        return nullptr;
    }

    CurrentIsolate storedCurrentIsolate = nullptr;
    MainPort storedMainPort = nullptr;
    OwnsIsolate storedOwnsIsolate = nullptr;
};

}  // namespace polyglue::dart

#endif
