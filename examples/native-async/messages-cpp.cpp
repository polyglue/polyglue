#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

#include <polyglue/service-registry.hpp>

using app::async_example::Message;
using app::async_example::Messages;

namespace app::async_example::check {

class Repository final : public Messages::Provider {
   public:
    void echo(Message input, polyglue::Completion<Message> completion) override {
        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "bad result") {
            input.assign(1, static_cast<char>(0xff));

            if (completion.complete(input) != polyglue::Status::InvalidDescriptor) {
                std::abort();
            }

            return;
        }

        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace app::async_example::check

using app::async_example::check::Repository;

int main() {
    polyglue::ServiceRegistry::set<Messages>(std::make_shared<Repository>());
    auto client = polyglue::ServiceRegistry::get<Messages>();
    const std::string unicode("\xc3\xa9\0\xf0\x9f\x92\xa1", 7);
    const Message input{{unicode}, {0xff, 0, 0x80}};
    const auto result = client->echo(input).get();

    if (result.text.value != unicode || result.data != input.data || !client->text("").get().empty()) {
        return EXIT_FAILURE;
    }

    auto rejected = client->text("bad result");

    try {
        (void)rejected.get();
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidDescriptor) {
            return EXIT_FAILURE;
        }
    }

    client.reset();
    polyglue::ServiceRegistry::clear<Messages>();
    return EXIT_SUCCESS;
}
