#include <cstddef>
#include <new>

#include "fault-injector.hpp"

// The replaced allocation operators route every C++ allocation of the binary through the fault injector, so an armed sweep can fail any of them.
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
