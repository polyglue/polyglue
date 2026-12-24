#ifndef APP_MAPS_STREAM_PUMP_HPP
#define APP_MAPS_STREAM_PUMP_HPP

#include <cstddef>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/stream-source.hpp>
#include <utility>
#include <vector>

namespace app::maps {

// Offers values of the app while the reader asks for them. A value that does not convert ends the stream with that failure.
template <typename Element, typename Codec>
class StreamPump final : public std::enable_shared_from_this<StreamPump<Element, Codec>> {
   public:
    using Source = polyglue::StreamSource<Element, Codec>;
    using Producer = polyglue::StreamProducer<Element, Codec>;

    StreamPump(Producer producer, std::vector<Element> values) : storedProducer(std::move(producer)), storedValues(std::move(values)) {}

    static Source start(std::vector<Element> values) {
        auto [producer, source] = Source::create();
        const auto pump = std::make_shared<StreamPump>(std::move(producer), std::move(values));
        pump->offer();
        return std::move(source);
    }

   private:
    void offer() {
        try {
            offerWanted();
        } catch (const polyglue::RuntimeError& error) {
            (void)storedProducer.fail(error.status(), error.what());
        }
    }

    void offerWanted() {
        while (storedNext < storedValues.size()) {
            const auto status = storedProducer.offer(storedValues[storedNext]);

            if (status == polyglue::Status::NotReady) {
                (void)storedProducer.watch([pump = this->shared_from_this()] { pump->offer(); });
                return;
            }

            // The reader cancelled, so nobody waits for the other values.
            if (status != polyglue::Status::Ok) {
                return;
            }

            ++storedNext;
        }

        (void)storedProducer.end();
    }

    Producer storedProducer;
    std::vector<Element> storedValues;
    std::size_t storedNext = 0;
};

}  // namespace app::maps

#endif
