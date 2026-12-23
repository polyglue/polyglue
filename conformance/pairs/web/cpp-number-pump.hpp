#ifndef CONFORMANCE_PAIRS_CPP_NUMBER_PUMP_HPP
#define CONFORMANCE_PAIRS_CPP_NUMBER_PUMP_HPP

#include <cstdint>
#include <memory>
#include <polyglue/status.hpp>
#include <utility>

namespace conformance::pairs {

// Offers numbers while the reader asks for them. The watch for its next request keeps the pump alive.
template <typename Producer, typename Sent, typename Finish>
class CppNumberPump : public std::enable_shared_from_this<CppNumberPump<Producer, Sent, Finish>> {
   public:
    CppNumberPump(Producer producer, int32_t count, Sent sent, Finish finish) : storedProducer(std::move(producer)), storedCount(count), storedSent(std::move(sent)), storedFinish(std::move(finish)) {}

    void offer() {
        while (storedNext < storedCount) {
            const auto status = storedProducer.offer(storedNext);

            if (status == polyglue::Status::NotReady) {
                storedProducer.watch([pump = this->shared_from_this()] { pump->offer(); });
                return;
            }

            if (status != polyglue::Status::Ok) {
                break;
            }

            ++storedNext;
            storedSent(storedNext);
        }

        storedFinish(storedProducer);
    }

   private:
    Producer storedProducer;
    int32_t storedCount;
    Sent storedSent;
    Finish storedFinish;
    int32_t storedNext = 0;
};

}  // namespace conformance::pairs

#endif
