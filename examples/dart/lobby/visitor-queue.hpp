#pragma once

#include <array>
#include <cstddef>
#include <lobby/Lobby.hpp>
#include <memory>
#include <string>
#include <utility>

#include "porter-notes.hpp"

namespace lobby {

// Produces the visitors without a thread: the reader that takes one runs the producer, which notes it and offers the next.
class VisitorQueue final : public std::enable_shared_from_this<VisitorQueue> {
   public:
    using Visitors = decltype(std::declval<Lobby&>().visitors());
    using Producer = decltype(Visitors::create(1).first);

    VisitorQueue(std::shared_ptr<PorterNotes> notes, Producer producer) : notes(std::move(notes)), producer(std::move(producer)) {}

    static Visitors open(std::shared_ptr<PorterNotes> notes) {
        auto [producer, source] = Visitors::create(1);
        std::make_shared<VisitorQueue>(std::move(notes), std::move(producer))->advance();
        return std::move(source);
    }

   private:
    void advance() {
        while (next < names.size()) {
            const auto status = producer.offer(names[next]);

            if (status == polyglue::Status::NotReady) {
                // clang-format off
                (void)producer.watch([self = shared_from_this()] { self->resume(); });
                // clang-format on
                return;
            }

            if (status != polyglue::Status::Ok) {
                return;
            }

            ++next;
        }

        (void)producer.end();
    }

    void resume() {
        notes->add("visitors resumed");
        advance();
    }

    inline static const std::array<std::string, 3> names{"Ana", "Rui", "Eva"};
    std::shared_ptr<PorterNotes> notes;
    Producer producer;
    std::size_t next = 0;
};

}  // namespace lobby
