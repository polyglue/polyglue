#include "polyglue-native.hpp"
#include "values-interop.h"
#include "values-fixture.h"

#include <cstdint>
#include <string>
#include <vector>

int main() {
    pg_token context{};
    pg_token c_owner{};
    pg_token cpp_owner{};
    value_fixture fixture{};
    REQUIRE(pg_context_open(&context) == PG_OK);
    REQUIRE(bind_c_store(context, &fixture, &c_owner) == PG_OK);

    auto consumer = messages::Store::connect(c_owner);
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
        REQUIRE(error.status() == PG_INVALID_ARGUMENT);
    }

    REQUIRE(bind_cpp_value_store(context, &cpp_owner) == PG_OK);
    check_c_values(cpp_owner);

    auto cpp_consumer = messages::Store::connect(cpp_owner);

    try {
        (void)cpp_consumer->text("bad result");
        abort();
    } catch (const polyglue::RuntimeError& error) {
        REQUIRE(error.status() == PG_INVALID_DESCRIPTOR);
    }

    REQUIRE(pg_provider_release(c_owner) == PG_OK);
    REQUIRE(pg_provider_release(cpp_owner) == PG_OK);
    consumer.reset();
    cpp_consumer.reset();
    REQUIRE(fixture.destructions == 1);
    REQUIRE(pg_context_close(context) == PG_OK);
    REQUIRE(pg_context_release(context) == PG_OK);
}
