#include <cstdlib>
#include <memory>
#include <polyglue-native.hpp>
#include <string>

namespace app::greetings::check {

class RecordingListener final : public GreetingListener {
   public:
    void onGreeting(Greeting greeting) override {
        storedText = greeting.text;
    }

    std::string storedText;
};

class ForwardingRelay final : public GreeterRelay {
   public:
    std::shared_ptr<Greeter> forward(std::shared_ptr<Greeter> greeter, std::string name) override {
        greeter->greet(std::move(name));
        return greeter;
    }
};

class GreetingsCheck {
   public:
    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    // C++ calls the static factory directly.
    static void callStaticFactory() {
        const auto greeter = Greeter::create("Hello");
        require(greeter->greet("Ana").text == "Hello, Ana");
        require(greeter->greet("Bia").count == 2);
    }

    // Other languages reach the same factory through its C function, and the object comes back as an interface value.
    static void callThroughC() {
        polyglue_token owner{};
        require(polyglue_greetings_static_greeter_create(polyglue_bytes_view{reinterpret_cast<const uint8_t*>("Hi"), 2}, &owner, nullptr) == POLYGLUE_OK);
        const auto greeter = detail::Bridge<polyglue_greetings_interface_greeter_table>::fromOwner(owner);
        require(greeter->greet("Caio").text == "Hi, Caio");
    }

    // A listener implemented in the calling language reaches C++ as an ordinary argument.
    static void passListener() {
        const auto greeter = Greeter::create("Hey");
        const auto listener = std::make_shared<RecordingListener>();
        require(greeter->announce(listener, "Duda") == 1);
        require(listener->storedText == "Hey, Duda");
    }

    // A relay receives the C++ greeter and returns it, and C++ keeps calling the same object.
    static void relayGreeter() {
        const auto greeter = Greeter::create("Hey");
        const auto greeting = greeter->relay(std::make_shared<ForwardingRelay>(), "Eva");
        require(greeting.text == "Relayed, Eva" && greeting.count == 2);
    }
};

}  // namespace app::greetings::check

int main() {
    app::greetings::check::GreetingsCheck::callStaticFactory();
    app::greetings::check::GreetingsCheck::callThroughC();
    app::greetings::check::GreetingsCheck::passListener();
    app::greetings::check::GreetingsCheck::relayGreeter();
    return EXIT_SUCCESS;
}
