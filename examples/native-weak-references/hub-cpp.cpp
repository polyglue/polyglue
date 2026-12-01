#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

#include <polyglue/service-registry.hpp>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::hub::Hub;
using app::hub::Listener;
using app::hub::Watch;
using polyglue::WeakRef;

namespace app::hub::check {

// A listener answers with its base plus the length of what it hears.
class BaseListener final : public Listener::Provider {
   public:
    explicit BaseListener(int32_t base) : storedBase(base) {}

    void hear(std::string text, polyglue::Completion<int32_t> completion) override {
        CHECK(completion.complete(storedBase + static_cast<int32_t>(text.size())) == polyglue::Status::Ok);
    }

   private:
    int32_t storedBase;
};

// The hub keeps only a weak reference, so a listener whose owners are gone stops answering.
class WeakHub final : public Hub {
   public:
    std::shared_ptr<Listener> make(int32_t base) override {
        return Listener::wrap(std::make_shared<BaseListener>(base));
    }

    void keep(WeakRef<Listener> listener) override {
        storedListener = std::move(listener);
    }

    int32_t ping(std::string text) override {
        const auto listener = storedListener.lock();
        return listener ? listener->hear(std::move(text)).get() : -1;
    }

    WeakRef<Listener> current() override {
        return storedListener;
    }

    Watch watch(Watch watch) override {
        watch.name += "!";
        return watch;
    }

   private:
    WeakRef<Listener> storedListener;
};

class HubChecks {
   public:
    static void verify() {
        polyglue::ServiceRegistry::set<Hub>(std::make_shared<WeakHub>());
        const auto hub = polyglue::ServiceRegistry::get<Hub>();
        auto listener = hub->make(10);
        const WeakRef<Listener> weak(listener);

        hub->keep(weak);
        CHECK(hub->ping("abc") == 13);
        CHECK(weak.lock() && weak.lock()->hear("x").get() == 11);

        const auto watched = hub->watch(Watch{"door", weak, weak});
        CHECK(watched.name == "door!" && watched.target.lock()->hear("").get() == 10 && watched.backup.has_value());

        const auto current = hub->current();
        listener.reset();

        // The hub, the returned weak references and the record copies never kept the listener alive.
        CHECK(hub->ping("abc") == -1);
        CHECK(!weak.lock() && !current.lock() && !watched.target.lock() && !watched.backup->lock());
        verifyRejections();
        polyglue::ServiceRegistry::clear<Hub>();
    }

   private:
    static void verifyRejections() {
        try {
            const WeakRef<Listener> empty(std::shared_ptr<Listener>{});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }

        const auto hub = polyglue::ServiceRegistry::get<Hub>();

        try {
            hub->keep(WeakRef<Listener>());
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }
};

}  // namespace app::hub::check

int main() {
    app::hub::check::HubChecks::verify();
}
