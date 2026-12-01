#ifndef GREETINGS_CPP_GREETER_HPP
#define GREETINGS_CPP_GREETER_HPP

#include <polyglue-native.hpp>

#include <memory>
#include <string>

namespace app::greetings {

class CppGreeter final : public Greeter {
   public:
    explicit CppGreeter(std::string prefix) : storedPrefix(std::move(prefix)) {}

    Greeting greet(std::string name) override {
        ++storedCount;
        return {storedPrefix + ", " + name, storedCount};
    }

    int32_t announce(std::shared_ptr<GreetingListener> listener, std::string name) override {
        listener->onGreeting(greet(std::move(name)));
        return storedCount;
    }

   private:
    std::string storedPrefix;
    int32_t storedCount = 0;
};

}  // namespace app::greetings

#endif
