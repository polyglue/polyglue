#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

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
    polyglue_token context{};
    polyglue_token owner{};
    std::unique_ptr<Messages::Provider> provider = std::make_unique<Repository>();

    if (polyglue_context_open(&context) != POLYGLUE_OK || Messages::bind(context, provider, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    auto client = Messages::connect(owner);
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
    return polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
