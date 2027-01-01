#ifndef POLYGLUE_LIBRARY_LEASE_HPP
#define POLYGLUE_LIBRARY_LEASE_HPP

#include <polyglue/status.hpp>

namespace polyglue {

// Keeps the library that holds one code address loaded. The main program and code outside every library, such as a generated trampoline, are never unloaded, so their lease holds nothing.
class LibraryLease {
   public:
    LibraryLease() noexcept = default;
    ~LibraryLease();

    LibraryLease(const LibraryLease&) = delete;
    LibraryLease& operator=(const LibraryLease&) = delete;
    LibraryLease(LibraryLease&& other) noexcept;
    LibraryLease& operator=(LibraryLease&& other) noexcept;

    // Takes a lease on the library of the address. Never call it or drop a lease under the runtime lock, because the system loader has a lock of its own.
    static Status acquire(const void* address, LibraryLease& lease) noexcept;

    // Keeps the library of this core loaded until the process ends. The runtime is never destroyed, and a core cannot unmap the code it runs.
    static Status keepCore() noexcept;

   private:
    void* storedLibrary = nullptr;
};

}  // namespace polyglue

#endif
