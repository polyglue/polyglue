#ifndef POLYGLUE_DATA_STORAGE_HPP
#define POLYGLUE_DATA_STORAGE_HPP

#include <polyglue/data.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "context.hpp"
#include "resource-reservation.hpp"

namespace polyglue {

// Storage outlives every owner ticket and access lease, because each holds a shared reference to it.
// The deleter runs once when the last reference ends, which the runtime arranges outside its lock.
class DataStorage {
   public:
    DataStorage(std::shared_ptr<Context> context, ResourceReservation reservation, std::vector<std::uint8_t> bytes) noexcept : storedContext(std::move(context)), storedReservation(std::move(reservation)), owned(std::move(bytes)), storedData(owned.data()), storedSize(owned.size()) { storedCounted = storedContext->reserve(ContextCounter::data); }

    DataStorage(std::shared_ptr<Context> context, ResourceReservation reservation, std::uint8_t* data, std::uint64_t size, abi::DataDeleter deleter, void* cookie) noexcept : storedContext(std::move(context)), storedReservation(std::move(reservation)), storedData(data), storedSize(size), storedDeleter(deleter), storedCookie(cookie) { storedCounted = storedContext->reserve(ContextCounter::data); }

    // Lent storage names bytes a caller owns for one call. It has no deleter, and revoking it ends every access through any of its owners.
    DataStorage(std::shared_ptr<Context> context, std::uint8_t* data, std::uint64_t size, bool writable) noexcept : storedContext(std::move(context)), storedData(data), storedSize(size), storedLent(true), storedWritable(writable) { storedCounted = storedContext->reserve(ContextCounter::data); }

    ~DataStorage() {
        if (storedAccepted && storedDeleter != nullptr) {
            storedDeleter(storedCookie, storedData, storedSize);
        }

        // The memory is gone when its bytes return, and the bytes return before the context counts as drained.
        std::vector<std::uint8_t>().swap(owned);
        storedReservation.reset();

        if (storedCounted) {
            storedContext->retire(storedContext->liveData);
        }
    }

    DataStorage(const DataStorage&) = delete;
    DataStorage& operator=(const DataStorage&) = delete;

    // Adopted storage owns its deleter only after publication, so a failed adoption leaves the memory with the caller.
    void accept() noexcept { storedAccepted = true; }
    bool counted() const noexcept { return storedCounted; }
    std::uint8_t* data() const noexcept { return storedData; }
    std::uint64_t size() const noexcept { return storedSize; }
    Context& context() const noexcept { return *storedContext; }
    bool lent() const noexcept { return storedLent; }
    bool writable() const noexcept { return storedWritable; }
    std::atomic<std::uint64_t> owners{0};
    std::atomic<std::uint64_t> leases{0};
    bool writing = false;
    bool revoked = false;

   private:
    std::shared_ptr<Context> storedContext;
    ResourceReservation storedReservation;
    std::vector<std::uint8_t> owned;
    std::uint8_t* storedData;
    std::uint64_t storedSize;
    abi::DataDeleter storedDeleter = nullptr;
    void* storedCookie = nullptr;
    bool storedAccepted = false;
    bool storedCounted = false;
    bool storedLent = false;
    bool storedWritable = true;
};

// An owner ticket names a range of storage. Only the ticket that created writable storage may write, and only while it is the sole owner. The ticket that lent storage ends only by revoking it.
struct DataTicket {
    std::shared_ptr<DataStorage> storage;
    std::uint64_t offset;
    std::uint64_t length;
    bool writable;
    bool lending = false;
};

}  // namespace polyglue

#endif
