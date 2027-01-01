#ifndef GREETINGS_CPP_GREETER_HPP
#define GREETINGS_CPP_GREETER_HPP

#include <greetings/Badge.hpp>
#include <greetings/Greeter.hpp>
#include <greetings/GreeterRelay.hpp>
#include <greetings/Greeting.hpp>
#include <greetings/GreetingListener.hpp>
#include <greetings/Note.hpp>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace app::greetings {

class CppGreeter final : public Greeter {
   public:
    explicit CppGreeter(std::string prefix) : storedPrefix(std::move(prefix)) {}

    // An empty name fails with a safe message, which the caller in every language reads from the error details.
    Greeting greet(std::string name) override {
        if (name.empty()) {
            throw std::invalid_argument("A greeting needs a name");
        }

        ++storedCount;
        return {storedPrefix + ", " + name, storedCount};
    }

    int32_t announce(std::shared_ptr<GreetingListener> listener, std::string name) override {
        listener->onGreeting(greet(std::move(name)));
        return storedCount;
    }

    // C++ hands a new greeter to the relay and greets with the one the relay returns.
    Greeting relay(std::shared_ptr<GreeterRelay> relay, std::string name) override {
        const auto next = relay->forward(Greeter::create("Relayed"), name);
        return next->greet(std::move(name));
    }

    // The badge carries a new C++ greeter that greets with the badge title.
    Badge badge(std::string title) override {
        return Badge{title, Greeter::create(title)};
    }

    // C++ calls the listener inside the note and the optional copy with the same greeting.
    int32_t post(Note note, std::optional<std::shared_ptr<GreetingListener>> copy) override {
        const auto greeting = greet(std::move(note.name));
        note.listener->onGreeting(greeting);

        if (copy) {
            (*copy)->onGreeting(greeting);
        }

        return storedCount;
    }

   private:
    std::string storedPrefix;
    int32_t storedCount = 0;
};

}  // namespace app::greetings

#endif
