#include "library-lease.hpp"

#include <utility>

#if defined(_WIN32)
#include <windows.h>
#elif !defined(__EMSCRIPTEN__)
#include <dlfcn.h>

#if defined(__APPLE__)
#include <mach-o/loader.h>
#else
#include <link.h>
#include <sys/auxv.h>
#endif
#endif

namespace polyglue {

#if defined(_WIN32)

LibraryLease::~LibraryLease() {
    if (storedLibrary != nullptr) {
        FreeLibrary(static_cast<HMODULE>(storedLibrary));
    }
}

Status LibraryLease::acquire(const void* address, LibraryLease& lease) noexcept {
    HMODULE library = nullptr;

    // An address outside every module belongs to no library.
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, static_cast<LPCWSTR>(address), &library) == 0) {
        return GetLastError() == ERROR_MOD_NOT_FOUND ? Status::Ok : Status::UnavailablePlatform;
    }

    LibraryLease acquired;
    acquired.storedLibrary = library;
    lease = std::move(acquired);
    return Status::Ok;
}

Status LibraryLease::keepCore() noexcept {
    static const bool kept = [] {
        HMODULE library = nullptr;
        return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&LibraryLease::keepCore), &library) != 0;
    }();
    return kept ? Status::Ok : Status::UnavailablePlatform;
}

#elif defined(__EMSCRIPTEN__)

// A WebAssembly instance holds all of its code until the page or process drops it, so there is no library to lease.
LibraryLease::~LibraryLease() = default;

Status LibraryLease::acquire(const void*, LibraryLease&) noexcept {
    return Status::Ok;
}

Status LibraryLease::keepCore() noexcept {
    return Status::Ok;
}

#else

namespace detail {

class LoadedLibrary {
   public:
    // Opens another reference to the library that is already loaded at the address, and answers a null library for code that is never unloaded.
    static Status open(const void* address, int flags, void*& library) noexcept {
        Dl_info image{};
        library = nullptr;

        if (dladdr(address, &image) == 0 || isMainProgram(image.dli_fbase)) {
            return Status::Ok;
        }

        library = dlopen(image.dli_fname, RTLD_LAZY | RTLD_LOCAL | RTLD_NOLOAD | flags);
        return library != nullptr ? Status::Ok : Status::UnavailablePlatform;
    }

    // Android refuses this flag before API 23. The reference keepCore opens is never closed, so it keeps the library loaded there on its own.
#if defined(__ANDROID__) && __ANDROID_API__ < 23
    static constexpr int permanent = 0;
#else
    static constexpr int permanent = RTLD_NODELETE;
#endif

   private:
#if defined(__APPLE__)
    static bool isMainProgram(const void* base) noexcept {
        return static_cast<const mach_header*>(base)->filetype == MH_EXECUTE;
    }
#else
    // The kernel passes the address of the program headers of the main program.
    static bool isMainProgram(const void* base) noexcept {
        const auto* header = static_cast<const ElfW(Ehdr)*>(base);
        return reinterpret_cast<unsigned long>(base) + header->e_phoff == getauxval(AT_PHDR);
    }
#endif
};

}  // namespace detail

LibraryLease::~LibraryLease() {
    if (storedLibrary != nullptr) {
        dlclose(storedLibrary);
    }
}

Status LibraryLease::acquire(const void* address, LibraryLease& lease) noexcept {
    LibraryLease acquired;
    const auto status = detail::LoadedLibrary::open(address, 0, acquired.storedLibrary);

    if (status != Status::Ok) {
        return status;
    }

    lease = std::move(acquired);
    return Status::Ok;
}

Status LibraryLease::keepCore() noexcept {
    static const auto kept = [] {
        void* library = nullptr;
        return detail::LoadedLibrary::open(reinterpret_cast<const void*>(&LibraryLease::keepCore), detail::LoadedLibrary::permanent, library);
    }();
    return kept;
}

#endif

LibraryLease::LibraryLease(LibraryLease&& other) noexcept : storedLibrary(std::exchange(other.storedLibrary, nullptr)) {}

LibraryLease& LibraryLease::operator=(LibraryLease&& other) noexcept {
    std::swap(storedLibrary, other.storedLibrary);
    return *this;
}

}  // namespace polyglue
