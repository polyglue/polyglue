#include <cstddef>
#include <new>

#include "fault-injector.hpp"

// The replaced allocation operators route every C++ allocation of the binary through the fault injector, so an armed sweep can fail any of them.
// On macOS, the C++ library of the system grows text with its own operators when a process loads this binary later, so the count would miss blocks that are released here. The sweeps of C# and Dart load it like that and run on Linux and Windows.
using vault::sample::FaultInjector;

void* operator new(std::size_t size) {
    auto* memory = FaultInjector::allocate(size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void* operator new[](std::size_t size) {
    auto* memory = FaultInjector::allocate(size);

    if (memory == nullptr) {
        throw std::bad_alloc();
    }

    return memory;
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    return FaultInjector::allocate(size);
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return FaultInjector::allocate(size);
}

void operator delete(void* memory) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory) noexcept {
    FaultInjector::release(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    FaultInjector::release(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    FaultInjector::release(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    FaultInjector::release(memory);
}
