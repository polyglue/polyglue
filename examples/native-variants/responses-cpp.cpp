#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <replies/Envelope.hpp>
#include <replies/Flag.hpp>
#include <replies/Response.hpp>
#include <replies/Service.hpp>
#include <string>
#include <variant>

#include "responses-c.h"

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

// A variant names its case, so repeated payload types and several payload-free cases stay distinct.
int main() {
    polyglue::ServiceRegistry::set<replies::Service>(std::make_shared<Service>());

    {
        const auto service = polyglue::ServiceRegistry::get<replies::Service>();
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

    // A tag of a variant is only a number in C, so the C API checks it.
    CHECK(check_c_replies_caller() == 0);

    polyglue::ServiceRegistry::clear<replies::Service>();
    std::puts("Variants passed");
}
