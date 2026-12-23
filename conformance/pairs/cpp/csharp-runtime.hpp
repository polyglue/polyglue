#ifndef CONFORMANCE_PAIRS_CSHARP_RUNTIME_HPP
#define CONFORMANCE_PAIRS_CSHARP_RUNTIME_HPP

#include <coreclr_delegates.h>
#include <hostfxr.h>

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace conformance::pairs {

// Runs .NET inside the process of the other hosts. The build names the hosting library of the SDK and the folder of the app binary, which also holds the C# host, so C# opens the binary that is already in the process.
class CsharpRuntime {
   public:
    static void start() {
        const auto library = open(PAIRS_HOSTFXR);
        const auto initialize = find<hostfxr_initialize_for_runtime_config_fn>(library, "hostfxr_initialize_for_runtime_config");
        const auto read = find<hostfxr_get_runtime_delegate_fn>(library, "hostfxr_get_runtime_delegate");
        const auto close = find<hostfxr_close_fn>(library, "hostfxr_close");
        const std::filesystem::path folder(PAIRS_CSHARP_FOLDER);
        hostfxr_handle context = nullptr;
        void* loader = nullptr;
        auto status = initialize((folder / "PairsHost.runtimeconfig.json").c_str(), nullptr, &context);

        if (status == 0) {
            status = read(context, hdt_load_assembly_and_get_function_pointer, &loader);
        }

        close(context);
        require(status, "start");

        void* function = nullptr;
        const std::filesystem::path assembly = folder / "PairsHost.dll";
        const std::filesystem::path type("Conformance.CSharp.CSharpHost, PairsHost");
        const std::filesystem::path method("Call");
        const auto load = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(loader);
        require(load(assembly.c_str(), type.c_str(), method.c_str(), UNMANAGEDCALLERSONLY_METHOD, nullptr, &function), "load its host");
        storedCall = reinterpret_cast<Call>(function);
    }

    // Calls one function of the C# host with the name of a host and returns whether it is done. C# prints a failure.
    static bool call(const char* function, const std::string& host) {
        const auto result = storedCall(function, host.c_str());

        if (result < 0) {
            throw std::runtime_error(std::string("The C# host failed in ") + function + " with " + host);
        }

        return result == 1;
    }

    static void expect(const char* function, const std::string& host) {
        if (!call(function, host)) {
            throw std::runtime_error(std::string("The C# host did not finish ") + function + " with " + host);
        }
    }

   private:
    using Call = std::int32_t (*)(const char* function, const char* host);

    static inline Call storedCall = nullptr;

    static void* open(const char* path) {
        const std::filesystem::path file(path);
#ifdef _WIN32
        auto* library = reinterpret_cast<void*>(LoadLibraryW(file.c_str()));
#else
        auto* library = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif

        if (library == nullptr) {
            throw std::runtime_error(std::string("C# could not open ") + path);
        }

        return library;
    }

    template <typename Function>
    static Function find(void* library, const char* name) {
#ifdef _WIN32
        auto* address = reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
#else
        auto* address = dlsym(library, name);
#endif

        if (address == nullptr) {
            throw std::runtime_error(std::string("C# could not find ") + name);
        }

        return reinterpret_cast<Function>(address);
    }

    static void require(std::int32_t status, const char* action) {
        if (status != 0) {
            throw std::runtime_error(std::string("C# could not ") + action + ", status " + std::to_string(status));
        }
    }
};

}  // namespace conformance::pairs

#endif
