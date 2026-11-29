#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

using app::async_example::Message;
using app::async_example::Messages;

class Repository final : public Messages::Provider {
   public:
    void echo(Message input, polyglue::Completion<Message> completion) override {
        if (completion.complete(input) != PG_OK) {
            std::abort();
        }
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "bad result") {
            input.assign(1, static_cast<char>(0xff));

            if (completion.complete(input) != PG_INVALID_DESCRIPTOR) {
                std::abort();
            }

            return;
        }

        if (completion.complete(input) != PG_OK) {
            std::abort();
        }
    }
};

int main() {
    pg_token context{};
    pg_token owner{};
    std::unique_ptr<Messages::Provider> provider = std::make_unique<Repository>();

    if (pg_context_open(&context) != PG_OK || Messages::bind(context, provider, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    auto client = Messages::connect(context, owner);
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
        if (error.status() != PG_INVALID_DESCRIPTOR) {
            return EXIT_FAILURE;
        }
    }

    client.reset();
    return pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
