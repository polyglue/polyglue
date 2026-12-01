#include <cstdint>
#include <string>
#include <vector>

#include <polyglue/service-registry.hpp>

#include "polyglue-native.hpp"
#include "values-fixture.h"
#include "values-interop.h"

int main() {
    // The C store and then the C++ store take the service slot, and the other language calls each one there.
    polyglue_token context{};
    polyglue_token cOwner{};
    polyglue_token cppOwner{};
    value_fixture fixture{};
    REQUIRE(polyglue_runtime_context(&context) == POLYGLUE_OK);
    REQUIRE(bind_c_store(context, &fixture, &cOwner) == POLYGLUE_OK);
    REQUIRE(polyglue_service_set(polyglue_messages_interface_store_service_key(), cOwner) == POLYGLUE_OK);

    auto consumer = polyglue::ServiceRegistry::get<messages::Store>();
    const std::string text("\xc3\xa9\x00\xf0\x9f\x92\xa1", 7);
    const std::vector<std::uint8_t> bytes{0xff, 0, 0x80};
    const messages::Packet packet{bytes, {text, true}};
    const auto answer = consumer->echo(packet);
    REQUIRE(answer.payload == bytes);
    REQUIRE(answer.header.text == text);
    REQUIRE(answer.header.active);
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

    REQUIRE(set_cpp_value_store_service() == POLYGLUE_OK);
    REQUIRE(get_value_store_service(&cppOwner) == POLYGLUE_OK);
    check_c_values(cppOwner);

    auto cppConsumer = polyglue::ServiceRegistry::get<messages::Store>();

    try {
        (void)cppConsumer->text("bad result");
        abort();
    } catch (const polyglue::RuntimeError& error) {
        REQUIRE(error.status() == polyglue::Status::InvalidDescriptor);
    }

    REQUIRE(polyglue_provider_release(cOwner) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(cppOwner) == POLYGLUE_OK);
    consumer.reset();
    cppConsumer.reset();
    polyglue::ServiceRegistry::clear<messages::Store>();
    REQUIRE(fixture.destructions == 1);
}
