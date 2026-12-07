#include <cstdint>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "messages.hpp"
#include "values-handover.h"

int main() {
    // The C store and then the C++ store take the service slot, and the other language calls each one there.
    value_fixture fixture{};
    set_c_store_service(&fixture);

    auto consumer = polyglue::ServiceRegistry::get<messages::Store>();
    const std::string text("\xc3\xa9\x00\xf0\x9f\x92\xa1", 7);
    const std::vector<std::uint8_t> bytes{0xff, 0, 0x80};
    const messages::Letter letter{bytes, {text, true}};
    const auto answer = consumer->echo(letter);
    REQUIRE(answer.payload == bytes);
    REQUIRE(answer.envelope.text == text);
    REQUIRE(answer.envelope.active);
    REQUIRE(consumer->text(text) == text);
    REQUIRE(consumer->text({}).empty());
    REQUIRE(consumer->binary({}).empty());
    REQUIRE(consumer->binary(bytes) == bytes);
    REQUIRE(consumer->length(text) == text.size());

    try {
        (void)consumer->text(std::string(1, static_cast<char>(0xff)));
        abort();
    } catch (const polyglue::RuntimeError& error) {
        REQUIRE(error.status() == polyglue::Status::InvalidArgument);
    }

    check_cpp_store_from_c();

    auto cppConsumer = polyglue::ServiceRegistry::get<messages::Store>();

    try {
        (void)cppConsumer->text("bad result");
        abort();
    } catch (const polyglue::RuntimeError& error) {
        REQUIRE(error.status() == polyglue::Status::InvalidDescriptor);
    }

    consumer.reset();
    cppConsumer.reset();
    polyglue::ServiceRegistry::clear<messages::Store>();
    REQUIRE(fixture.destructions == 1);
}
