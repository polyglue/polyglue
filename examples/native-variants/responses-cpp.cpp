#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <variant>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using replies::Flag;
using replies::Response;

namespace replies::check {

class Service final : public replies::Service {
   public:
    Response find(uint64_t id) override {
        switch (id) {
            case 1:
                return {Response::Success{{1, "Ana"}}};
            case 2:
                return {Response::Failure{"denied"}};
            case 3:
                return {Response::Retry{30}};
            case 4:
                return {Response::Timeout{30}};
            case 5:
                return {Response::NotFound{}};
            default:
                return {Response::Empty{}};
        }
    }

    replies::Envelope echo(replies::Envelope envelope) override { return envelope; }

    Flag toggle(Flag flag) override {
        if (std::holds_alternative<Flag::Level>(flag.value)) {
            return {Flag::Level{static_cast<uint8_t>(std::get<Flag::Level>(flag.value).value + 1)}};
        }

        return std::holds_alternative<Flag::On>(flag.value) ? Flag{Flag::Off{}} : Flag{Flag::On{}};
    }
};

}  // namespace replies::check

using replies::check::Service;

// Variant cases cross by tag, so repeated payload types and several payload-free cases stay distinct.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<replies::Service>(std::make_unique<Service>());
    CHECK(replies::Service::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto service = replies::Service::connect(owner);
        const auto success = service->find(1);
        CHECK(std::holds_alternative<Response::Success>(success.value) && std::get<Response::Success>(success.value).value.name == "Ana");
        CHECK(std::get<Response::Failure>(service->find(2).value).value == "denied");
        CHECK(service->find(3).value.index() == 2 && service->find(4).value.index() == 3);
        CHECK(std::holds_alternative<Response::NotFound>(service->find(5).value));
        CHECK(std::holds_alternative<Response::Empty>(service->find(6).value));

        CHECK(std::holds_alternative<Flag::Off>(service->toggle({Flag::On{}}).value));
        CHECK(std::get<Flag::Level>(service->toggle({Flag::Level{7}}).value).value == 8);

        const replies::Envelope envelope{{Response::Failure{"x"}}, {Flag::Level{3}}, Response{Response::Retry{2}}, {{{Flag::On{}}}, {{Flag::Level{9}}}}};
        const auto copy = service->echo(envelope);
        CHECK(std::get<Response::Failure>(copy.response.value).value == "x");
        CHECK(std::get<Flag::Level>(copy.flag.value).value == 3);
        CHECK(copy.previous.has_value() && std::get<Response::Retry>(copy.previous->value).value == 2);
        CHECK(copy.history.size() == 2 && std::get<Flag::Level>(copy.history[1].flag.value).value == 9);
    }

    polyglue_replies_variant_flag invalid{};
    invalid.tag = 9;
    polyglue_replies_variant_flag result{};
    CHECK(polyglue_replies_call_service_toggle(owner, invalid, &result) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Variants passed");
}
