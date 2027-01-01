#ifndef CONFORMANCE_PAIRS_HOST_LIBRARY_HPP
#define CONFORMANCE_PAIRS_HOST_LIBRARY_HPP

#include <filesystem>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace conformance::pairs {

// The library that starts the runtime of a host, such as the JVM. It stays open until the process ends.
class HostLibrary {
   public:
    explicit HostLibrary(const char* path) {
        const std::filesystem::path file(path);
#ifdef _WIN32
        storedLibrary = LoadLibraryW(file.c_str());
#else
        storedLibrary = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif

        if (storedLibrary == nullptr) {
            throw std::runtime_error(std::string("The process could not open ") + path);
        }
    }

    template <typename Function>
    Function find(const char* name) const {
#ifdef _WIN32
        auto* address = reinterpret_cast<void*>(GetProcAddress(storedLibrary, name));
#else
        auto* address = dlsym(storedLibrary, name);
#endif

        if (address == nullptr) {
            throw std::runtime_error(std::string("The library of a host has no function ") + name);
        }

        return reinterpret_cast<Function>(address);
    }

   private:
#ifdef _WIN32
    HMODULE storedLibrary = nullptr;
#else
    void* storedLibrary = nullptr;
#endif
};

}  // namespace conformance::pairs

#endif
