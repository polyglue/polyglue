#ifndef APP_ADVANCED_STREAM_PUMP_HPP
#define APP_ADVANCED_STREAM_PUMP_HPP

#include <cstddef>
#include <memory>
#include <polyglue/stream-source.hpp>
#include <utility>
#include <vector>

namespace app::advanced::fixture {

// WebAssembly has no threads, so a stream cannot wait in send. The pump offers items while the reader asks for them and watches for the next request, and the watch keeps it alive until every item is offered or the reader cancels.
template <typename T, typename Traits>
class StreamPump : public std::enable_shared_from_this<StreamPump<T, Traits>> {
   public:
    StreamPump(polyglue::StreamProducer<T, Traits> producer, std::vector<T> items) : storedProducer(std::move(producer)), storedItems(std::move(items)) {}

    static polyglue::StreamSource<T, Traits> start(std::vector<T> items) {
        auto [producer, source] = polyglue::StreamSource<T, Traits>::create();
        const auto pump = std::make_shared<StreamPump>(std::move(producer), std::move(items));
        pump->offer();
        return std::move(source);
    }

   private:
    void offer() {
        while (storedNext < storedItems.size()) {
            const auto status = storedProducer.offer(storedItems[storedNext]);

            if (status == polyglue::Status::NotReady) {
                (void)storedProducer.watch([pump = this->shared_from_this()] { pump->offer(); });
                return;
            }

            if (status != polyglue::Status::Ok) {
                return;
            }

            ++storedNext;
        }

        (void)storedProducer.end();
    }

    polyglue::StreamProducer<T, Traits> storedProducer;
    std::vector<T> storedItems;
    std::size_t storedNext = 0;
};

}  // namespace app::advanced::fixture

#endif
