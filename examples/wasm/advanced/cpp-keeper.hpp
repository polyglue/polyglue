#ifndef APP_ADVANCED_CPP_KEEPER_HPP
#define APP_ADVANCED_CPP_KEEPER_HPP

#include <cstdint>
#include <memory>
#include <polyglue/cancellation-source.hpp>
#include <polyglue/runtime-error.hpp>
#include <string>

#include "advanced.hpp"
#include "count-pump.hpp"
#include "cpp-dog.hpp"

namespace app::advanced::fixture {

class CppKeeper final : public Keeper {
   public:
    std::shared_ptr<Resident> adopt() override {
        return std::make_shared<CppDog>();
    }

    std::string describe(std::shared_ptr<Animal> animal) override {
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs";
    }

    Page<Tag> tags(int32_t count) override {
        Page<Tag> page{};

        for (int32_t index = 0; index < count; ++index) {
            page.items.push_back(Tag{"tag" + std::to_string(index), index * 10});
        }

        page.total = count;
        return page;
    }

    Page<int64_t> counts(int32_t count) override {
        Page<int64_t> page{};

        for (int32_t index = 0; index < count; ++index) {
            page.items.push_back(INT64_MIN + index);
        }

        page.total = count;
        return page;
    }

    Int64Stream count(int64_t limit) override {
        return CountPump::start(limit);
    }

    Int64Stream relay(std::shared_ptr<Feed> feed) override {
        return feed->values();
    }

    // Text and record items cross their own byte values in each direction, so JavaScript reads back the names and tags it produced.
    decltype(std::declval<Feed&>().names()) relayNames(std::shared_ptr<Feed> feed) override {
        return feed->names();
    }

    decltype(std::declval<Feed&>().labels()) relayLabels(std::shared_ptr<Feed> feed) override {
        return feed->labels();
    }

    decltype(std::declval<Feed&>().pages()) relayPages(std::shared_ptr<Feed> feed) override {
        return feed->pages();
    }

    // Each dog is a reference the stream keeps, so JavaScript calls it after the item was read.
    decltype(std::declval<Feed&>().dogs()) relayDogs(std::shared_ptr<Feed> feed) override {
        return feed->dogs();
    }

    // Each photo is a shared buffer the stream keeps, so JavaScript reads it after the item was taken.
    decltype(std::declval<Feed&>().photos()) relayPhotos(std::shared_ptr<Feed> feed) override {
        return feed->photos();
    }

    // A JavaScript feed sees an open token as an open signal, and a token cancelled before the call stops the call before it reaches JavaScript.
    int32_t check(std::shared_ptr<Feed> feed) override {
        polyglue::CancellationSource cancelled;
        cancelled.cancel();
        const polyglue::CancellationSource open;

        if (feed->aborted(open.token())) {
            return 0;
        }

        try {
            static_cast<void>(feed->aborted(cancelled.token()));
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::Cancelled ? 1 : 0;
        }

        return 0;
    }
};

}  // namespace app::advanced::fixture

#endif
