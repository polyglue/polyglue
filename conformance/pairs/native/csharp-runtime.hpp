#ifndef CONFORMANCE_PAIRS_CSHARP_RUNTIME_HPP
#define CONFORMANCE_PAIRS_CSHARP_RUNTIME_HPP

#include <coreclr_delegates.h>
#include <hostfxr.h>

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "host-library.hpp"

namespace conformance::pairs {

// Runs .NET inside the process of the other hosts. The build names the hosting library of the SDK and the folder of the app binary, which also holds the C# host, so C# opens the binary that is already in the process.
class CsharpRuntime {
   public:
    // Calls one action of the C# host with the name of a host and returns whether it is done. The first call starts .NET, and C# prints a failure.
    static bool run(const std::string& action, const std::string& other) {
        static const Call call = start();
        const auto result = call(action.c_str(), other.c_str());

        if (result < 0) {
            throw std::runtime_error("The C# host failed in " + action + " with " + other);
        }

        return result == 1;
    }

   private:
    using Call = std::int32_t (*)(const char* action, const char* other);

    static Call start() {
        const HostLibrary library(PAIRS_HOSTFXR);
        const auto initialize = library.find<hostfxr_initialize_for_runtime_config_fn>("hostfxr_initialize_for_runtime_config");
        const auto read = library.find<hostfxr_get_runtime_delegate_fn>("hostfxr_get_runtime_delegate");
        const auto close = library.find<hostfxr_close_fn>("hostfxr_close");
        const std::filesystem::path folder(PAIRS_FOLDER);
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
        return reinterpret_cast<Call>(function);
    }

    static void require(std::int32_t status, const char* action) {
        if (status != 0) {
            throw std::runtime_error(std::string("C# could not ") + action + ", status " + std::to_string(status));
        }
    }
};

}  // namespace conformance::pairs

#endif
